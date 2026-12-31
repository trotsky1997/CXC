#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare x86-64 object and diagnostic bytes with an independent pre-change compiler."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile


def require(value, message):
    if not value:
        raise RuntimeError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def fixtures():
    # Every definition has short and long edges, and relocations before,
    # between and after the jumps. Use both foldable and escaping values.
    rows = ['extern "C" int call(int);', 'extern "C" int counter;']
    for i in range(48):
        rows.extend((f'extern "C" int test{i}(int x) {{',
                     f'int a = call(x + {i});',
                     'while (x > 0) { if (a & 1) ++counter; else a += x; --x; }',
                     'if (a != 7) {'))
        rows.extend(f'a = call(a + {k + i});' for k in range(24))
        rows.extend(('}', 'return a > counter ? call(a) : counter;', '}'))
    yield "branches", "\n".join(rows), True
    yield "switch", """
extern "C" int table(int n, int v) {
    switch (n) {
    case 0: return v+5; case 1: return v*n; case 2: return -v;
    case 3: return v-8; case 4: return n+7; case 5: return v/9;
    case 6: return v%7; case 7: return n-v; default: return v+9;
    }
}
""", True
    yield "assembly", """
extern "C" int flag(int n) {
    if (n) asm volatile("nop" ::: "memory");
    return n ? 33 : 4;
}
""", True
    source = Path(__file__).resolve().parent / "fixtures/native_constructor_shared_returns/returns.cpp"
    yield "ctor", source.read_text(encoding="utf-8"), True
    yield "negative", "int fail(int v) { return v + ; }\n", False


def compile_one(compiler, directory, filename, valid, flags, output, hosted, stats):
    diag = directory / "out.diagnostic.json"
    obj = directory / output
    diag.unlink(missing_ok=True)
    obj.unlink(missing_ok=True)
    argv = [str(compiler), "--target=linux", "-nostdinc", "-nostdinc++"]
    if hosted:
        argv.append("-std=c++23")
    else:
        root = compiler.parent.parent / "sysroot"
        argv += ["--backend=native", "--compile-device=cpu", "-std=c++29",
                 "--sysroot=" + str(root), "--sdk-component=freestanding-runtime",
                 "-ffreestanding", "-fno-strict-aliasing"]
    if stats:
        argv.append("--stats")
    argv += [*flags, "--diagnostic-facts=" + str(diag), "-c", str(directory / filename), "-o", str(obj)]
    run = subprocess.run(argv, cwd=directory, capture_output=True, timeout=120)
    require(run.returncode == (0 if valid else 1), (filename, flags, argv, run.returncode, run.stderr))
    facts = json.loads(diag.read_bytes())
    require(facts["schema"] == "cxc.native-diagnostic-facts.v1" and facts["accepted"] is valid
            and facts["complete"] and (valid or facts["diagnosticCount"] > 0), (filename, facts))
    require(obj.is_file() == valid, (filename, "unexpected object publication"))
    data = obj.read_bytes() if valid else b""
    require(not valid or (data[:5] == b"\x7fELF\x02" and data[18:20] == b"\x3e\0"), "not ELF64 x86-64")
    return data, diag.read_bytes(), run.returncode, run.stdout, run.stderr


def counters(stderr):
    rows = [s for s in stderr.decode().splitlines() if s.startswith("cppgm compile stats ")]
    require(len(rows) == 1, stderr)
    fields = dict(re.findall(r"(\w+)=([0-9]+)\b", rows[0]))
    return {k: int(fields[k]) for k in ("functions", "code_bytes", "short_branches", "long_branches",
                                       "code_fixups", "encode_passes", "encode_mir_visits")}


def compare(base, candidate, hosted, directory):
    results = []
    for name, source, valid in fixtures():
        src = directory / (name + ".cpp")
        src.write_text(source, encoding="utf-8")
        variants = [(["-O0"], "out.obj")]
        if valid:
            variants.append((["-O2"], "out.obj"))
        if name in ("branches", "ctor"):
            variants.extend([(["-O1"], "out.obj"), (["-O0", "-g"], "out.obj")])
            if hosted:
                variants.append((["-O0"], "host.o"))
        for flags, output in variants:
            old, new = (compile_one(c, directory, src.name, valid, flags, output, hosted, False)
                        for c in (base, candidate))
            require(old == new, (name, flags, output, "object, diagnostic or stream mismatch"))
            data, diag, status, stdout, stderr = new
            row = {"case": name, "options": flags, "output": output, "status": status, "bytes": len(data),
                   "object": digest(data) if valid else None, "diagnostic": digest(diag),
                   "stdout": digest(stdout), "stderr": digest(stderr)}
            if not hosted and name == "branches" and flags == ["-O0"]:
                measured = []
                for c in (base, candidate):
                    observed = compile_one(c, directory, src.name, True, flags, output, False, True)
                    require(observed[:3] == old[:3], "statistics changed the artifact or diagnostic")
                    measured.append(counters(observed[-1]))
                a, b = measured
                for key in ("functions", "short_branches", "long_branches", "code_fixups", "code_bytes"):
                    require(a[key] == b[key] and b[key] > 0, (key, a, b))
                for key in ("encode_passes", "encode_mir_visits"):
                    require(0 < b[key] < a[key], (key, a, b))
                row.update(before=a, after=b)
            results.append(row)
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", required=True, type=Path)
    parser.add_argument("--candidate", required=True, type=Path)
    parser.add_argument("--hosted", action="store_true", help="use hosted cppgm, including host EH .o, no SDK counters")
    args = parser.parse_args()
    base, candidate = args.reference.resolve(strict=True), args.candidate.resolve(strict=True)
    ids = [digest(p.read_bytes()) for p in (base, candidate)]
    require(ids[0] != ids[1], "supply a separate pre-change reference")
    with tempfile.TemporaryDirectory(prefix="s40header-codegen-") as tmp:
        rows = compare(base, candidate, args.hosted, Path(tmp).resolve())
    print(json.dumps({"schema": "cxc.s40header-codegen.v1", "hosted": args.hosted, "compilers": ids,
                      "actions": rows}, indent=2))


if __name__ == "__main__":
    main()
