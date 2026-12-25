#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Independent S01 PA1–4 Native preprocessing, resource and artifact gates."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

MACRO_COUNT = 256
CONDITIONAL_DEPTH = 512
INCLUDE_LIMIT = 200


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    audit = parser.add_mutually_exclusive_group(required=True)
    audit.add_argument("--strace", type=Path)
    audit.add_argument("--without-process-audit", action="store_true",
                       help="run actual Native resource/artifact gates only; exec audit remains unverified")
    parser.add_argument("--audit-log", type=Path,
                        help="retain actual execve/execveat records, requires strace")
    args = parser.parse_args()
    cxc = args.compiler.resolve()
    tracer = args.strace.resolve() if args.strace else None
    if args.audit_log and not tracer:
        parser.error("--audit-log requires --strace")
    audit_log = args.audit_log.resolve() if args.audit_log else None
    if audit_log:
        audit_log.write_text("")
    native = [
        str(cxc), "--backend=native", "--compile-device=cpu",
        "--target=linux", "-std=c++23", "-nostdinc",
    ]
    with tempfile.TemporaryDirectory(prefix="cxc-native-s01-r2-") as tmp:
        work = Path(tmp)
        exec_count = 0

        def run(label, argv, error=None):
            nonlocal exec_count
            logfile = work / (label + ".exec")
            command = ([str(tracer), "-f", "-qq", "-s", "512", "-e",
                        "trace=execve,execveat", "-o", str(logfile), "--", *argv]
                       if tracer else argv)
            proc = subprocess.run(command, cwd=work, capture_output=True,
                                  text=True, timeout=75)
            paths = []
            if tracer:
                trace = logfile.read_text()
                if audit_log:
                    with audit_log.open("a") as retained:
                        retained.write(f"=== {label} ===\n{trace}\n")
                calls = re.findall(r'execve\(("(?:[^"\\]|\\.)*"),', trace)
                paths = [json.loads(call) for call in calls]
                # Native frontend and linker are in-process CXC functions.
                # An attempted foreign executable is also a failure even
                # if it later fails to start. PATH is not poisoned.
                assert paths and all(Path(p).resolve() == cxc for p in paths), (label, trace)
                # An execveat path could not be attested by this harness.
                assert "execveat(" not in trace, (label, trace)
                exec_count += len(paths)
            if error is None:
                assert proc.returncode == 0, (label, proc.returncode, proc.stdout, proc.stderr)
            else:
                assert 0 < proc.returncode < 126 and re.search(error, proc.stderr, re.I), (
                    label, proc.returncode, proc.stdout, proc.stderr
                )
            if error is not None:
                match = next(line for line in proc.stderr.splitlines() if re.search(error, line, re.I))
                print(f"{label}: observed diagnostic: {match}", flush=True)
            print(f"{label}: compiler_rc={proc.returncode}, exec_audit="
                  f"{len(paths) if tracer else 'not-observed'}", flush=True)
            return proc

        def compile_positive(name, expected, stats=True):
            obj = work / (name + ".o")
            argv = native + ["--strict"]
            if stats:
                argv += ["--stats"]
            proc = run(name + "-compile", argv + ["-c", name + ".cpp", "-o", obj.name])
            # A genuine ELF relocatable produced by the selected Native route.
            data = obj.read_bytes()
            assert data.startswith(b"\x7fELF\x02\x01") and data[16:18] == b"\x01\x00"
            if stats:
                # These are real production work counters, not timing targets
                # or a comparison with an unrelated baseline.
                rows = [line for line in proc.stderr.splitlines()
                        if line.startswith("cppgm compile stats ")]
                assert len(rows) == 1, (name, proc.stderr)
                fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
                assert int(fields["functions"]) >= 1
                assert int(fields["lowir_instructions"]) >= 1
                assert int(fields["code_bytes"]) >= 1
                print(f"{name}: functions={fields['functions']} "
                      f"lowir={fields['lowir_instructions']} code_bytes={fields['code_bytes']}", flush=True)
            app = work / (name + "-app")
            run(name + "-link", native + ["--linker=cxclinker", obj.name, "-o", app.name])
            proc = subprocess.run([str(app)], cwd=work, capture_output=True, timeout=10)
            assert (proc.returncode, proc.stdout, proc.stderr) == (expected, b"", b""), (
                name, proc.returncode, proc.stdout, proc.stderr
            )
            print(f"{name}: actual internal-link executable return={expected}", flush=True)
            return obj

        # One exact workload: a 256-macro rescan chain and a 512-level
        # parenthesized controlling expression. It produces a trivial,
        # initialized scalar result; no later structural-language feature.
        macro = "#define STEP_0 42\n"
        macro += "".join(f"#define STEP_{i} STEP_{i-1}\n" for i in range(1, MACRO_COUNT))
        macro += "#if " + "(" * CONDITIONAL_DEPTH + "1" + ")" * CONDITIONAL_DEPTH + "\n"
        macro += f"int main() {{ int answer = STEP_{MACRO_COUNT-1}; return answer; }}\n"
        macro += "#else\n#error controlling-expression changed\n#endif\n"
        (work / "macro.cpp").write_text(macro)
        # Existing AST telemetry exposes the actual PA1–4 counters; no AST
        # grammar or semantic coverage claim is made at this stage.
        ast = run("preprocessor-telemetry", [
            str(cxc), "emit", "ast", *native[1:], "--stats",
            "macro.cpp", "-o", "macro.ast",
        ])
        rows = [line for line in ast.stderr.splitlines() if line.startswith("cppgm stats ")]
        assert len(rows) == 1, ast.stderr
        fields = dict(re.findall(r"(\w+)=([^\s]+)", rows[0]))
        invocations = int(fields["invocations"])
        tokens = int(fields["pp_tokens"])
        assert invocations == MACRO_COUNT, fields
        # Bound directly from this input: directives, names, replacement
        # tokens, parentheses and its small fixed suffix. Generous allowance
        # for lexer bookkeeping, no historical performance baseline.
        assert MACRO_COUNT < tokens <= 8 * MACRO_COUNT + 4 * CONDITIONAL_DEPTH + 512, fields
        print(f"preprocessor: macro_invocations={invocations} pp_tokens={tokens} "
              f"conditional_parentheses={CONDITIONAL_DEPTH}", flush=True)
        good = compile_positive("macro", 42)

        # Native's documented include stack boundary: N nested headers
        # beneath the root, not N files including the root.
        def chain(name, depth):
            folder = work / name
            folder.mkdir()
            for n in range(1, depth + 1):
                item = folder / f"h{n}.hpp"
                content = f'#include "h{n+1}.hpp"\n' if n < depth else "#define END_VALUE 17\n"
                item.write_text(content)
            (work / (name + ".cpp")).write_text(
                f'#include "{name}/h1.hpp"\nint main() {{ return END_VALUE; }}\n'
            )

        chain("limit", INCLUDE_LIMIT)
        chain("too_deep", INCLUDE_LIMIT + 1)
        compile_positive("limit", 17)
        # The failing invocation must not create a new object, and an
        # existing valid object must survive a failed replacement byte for
        # byte. This is the output transaction test, not a digest check.
        fresh = work / "fresh.o"
        preserved = work / "preserved.o"
        shutil.copyfile(good, preserved)
        previous = preserved.read_bytes()

        def rejected(name, source, message):
            for target in (fresh, preserved):
                run(name + "-" + target.stem, native + [
                    "--strict", "-c", source, "-o", target.name
                ], error=message)
                assert not fresh.exists(), (name, fresh)
                assert preserved.read_bytes() == previous, name

        rejected("include-over-limit", "too_deep.cpp", r"#include nested too deeply")
        (work / "invalid.cpp").write_text(
            "#if 1 / 0\nint main() { return 0; }\n#endif\n"
        )
        rejected("invalid-conditional", "invalid.cpp", r"invalid controlling expression")
        (work / "uninitialized.cpp").write_text("int main() { int x; return x; }\n")
        rejected("strict-uninitialized", "uninitialized.cpp", r"uninitialized|initializ")
        print(f"S01_NATIVE_PIPELINE_TRACE_PASS exec_audit={'passed' if tracer else 'not-observed'} "
              f"observed_cxc_execs={exec_count if tracer else 'n/a'} "
              f"max_nested_includes={INCLUDE_LIMIT} rejected_output_transactions=6", flush=True)


if __name__ == "__main__":
    main()
