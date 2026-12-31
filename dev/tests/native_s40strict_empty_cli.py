#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real production empty unit, paired linked execution, and strict source controls."""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as b


def require(value, message):
    if not value:
        raise RuntimeError(message)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--source-root", type=Path, default=ROOT)
    args = p.parse_args()
    source = args.source_root.resolve(strict=True)
    compiler = args.compiler.resolve(strict=True)
    sysroot = compiler.parent.parent / "sysroot"
    out = args.directory.resolve() / "generation1"
    require(not out.is_relative_to(compiler.parent.parent), "use a fresh directory outside the SDK")
    out.mkdir(parents=True)
    root = out.parent / "src"
    (root / "dev/src/support").mkdir(parents=True)
    base = b.base_command(compiler, sysroot, "freestanding-runtime")
    identity = b.strict_identity(compiler, sysroot, "freestanding-runtime", out)
    result = dict(stage="S40strict", completeGeneration=False, actions=[], status="blocked", controls=[])

    def record():
        (out / "observation.json").write_text(json.dumps(result, indent=2) + "\n")

    def run(label, source, flags=(), positive=False):
        if isinstance(source, str):
            path = root / "dev/src" / (label + ".cpp")
            path.write_text(source + "\n")
        else:
            path = source.resolve(strict=True)
        item = dict(id=label, source=str(path), sha256=b.sha256(path), flags=list(flags))
        row = b.compile_native_unit(root, base, out, item, identity=identity)
        result["actions" if positive else "controls"].append(row)
        record()
        obj = Path(row["object"])
        if positive:
            require(row["accepted"], "strict product rejected " + label)
            return row
        require(row["rc"] > 0 and not row["accepted"] and not obj.exists(), "unproved object " + label)
        rows = [json.loads(s) for s in Path(row["safetyReport"]).read_bytes().splitlines()]
        require(any(r["kind"] == "diagnostic" for r in rows) and
                rows[-1]["kind"] == "summary" and rows[-1]["accepted"] is False, "missing refusal " + label)

    unit = root / "dev/src/support/wasi_heap.cpp"
    original = source / unit.relative_to(root)
    unit.write_bytes(original.read_bytes())
    require(b.sha256(unit) == b.sha256(original), "production input mismatch")
    result["source"] = str(original)
    empty = run("support/wasi_heap", unit, positive=True)
    _, summary = b.strict_safety(Path(empty["safetyReport"]))
    require(all(summary.get(key) is True for key in ("emptyTranslationUnit", "emptyLowIR", "emptyObject")),
            "missing zero-object proof")
    ordinary = b.compile_native_unit(root, base, out, dict(id="ordinary", source=str(unit),
                                                        sha256=b.sha256(unit), flags=[]))
    result["ordinary"] = ordinary
    require(ordinary["accepted"] and ordinary["objectSha256"] == empty["objectSha256"],
            "ordinary empty ELF mismatch")
    live = run("main", "enum class Bits : unsigned char {}; int main(){return 42;}", positive=True)
    _, summary = b.strict_safety(Path(live["safetyReport"]))
    require(summary["functions"] == 1 and summary["enumDeclarationChecks"] == 1 and
            "emptyTranslationUnit" not in summary, "live enum path misclassified")
    link = result["link"] = b.link_native_units(root, base, out, result["actions"], identity=identity)
    record()
    require(link["accepted"], "internal strict link failed")
    execution, _ = b.invoke([out / "cxc"], root / "dev", out / "execute", expected=42)
    result["execution"] = execution
    require(execution["accepted"], "image did not return 42")

    run("prototype", "int f();")
    run("data", "volatile int value=42;")
    run("activated", "#if ENABLED\nint read(){int x;return x;}\n#endif", ["-DENABLED=1"])
    run("enum_only", "enum class Bits : unsigned char {};")
    run("wide", "enum class Bits : unsigned short {}; int main(){return 42;}")
    run("pre29", "// no declarations", ["-std=c++23"])
    result["status"] = "passed"
    record()
    print("Strict production empty TU linked and returned 42, 6 source controls rejected")


if __name__ == "__main__":
    main()
