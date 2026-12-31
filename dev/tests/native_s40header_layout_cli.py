#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare two hosted cppgm executables on the backends using the narrowed headers."""

import argparse
import hashlib
import json
from pathlib import Path
import shlex
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
WASM_CALLS = """
const fs = require('node:fs')
const program = new WebAssembly.Module(fs.readFileSync(process.argv[1]))
const api = new WebAssembly.Instance(program).exports
const calls = JSON.parse(process.argv[2])
for (const item of calls) {
    const result = api[item.export](...(item.args || []).map(Number))
    if (String(result) !== item.result) throw new Error(JSON.stringify({item, result}))
    console.log(item.export, result)
}
"""


def check(compiler, directory, apple, node):
    results = {}

    def command(label, argv, output=None, expected=0):
        if label in results:
            raise RuntimeError("duplicate action " + label)
        run = subprocess.run(argv, cwd=directory, capture_output=True, timeout=120)
        if run.returncode != expected:
            raise RuntimeError(f"{label} returned {run.returncode}\n{run.stderr.decode(errors='replace')}")
        row = {"status": run.returncode, "stdout": run.stdout.decode(), "stderr": run.stderr.decode()}
        if output:
            data = (directory / output).read_bytes()
            if not data:
                raise RuntimeError("empty " + output)
            row.update(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
        results[label] = row

    tests = ROOT / "dev/tests/fixtures"
    wasm = ROOT / "pa37/tests"
    for level in ("-O0", "-O2"):
        base = [compiler, "-std=c++23", level]
        # This fixture has repeated constructor exits, nested try blocks and
        # an exception from the final destructor of a shared return chain.
        source = tests / "native_constructor_shared_returns/returns.cpp"
        for options, suffix in ((["-S", "-emit-lowir"], "lowir"), (["-c"], "o")):
            out = f"returns{level}.{suffix}"
            command(out, [*base, "--target=linux", *options, source, "-o", out], out)

        if apple:
            for name in ("returns", "lean", "partial", "catches"):
                file = source if name == "returns" else tests / f"native_nested_initializer_lists/{name}.cpp"
                name += level
                out = name + ".arm.o"
                command(out, [*base, "--target=arm64-apple-macos", "-c", file, "-o", out], out)
                command(name + ".link", ["clang++", out, "-o", name])
                command(name + ".run", ["./" + name], expected=42)
                if name.startswith("lean"):
                    command(name + ".other", ["./" + name, "a", "b"], expected=42)

        for stem in ("control/300-source-recursive-indirect", "control/300-source-loop-memory",
                     "module/100-source-gnu-weak-alias"):
            case = wasm / stem
            oracle = json.loads(case.with_suffix(".wasm-expect").read_text())
            name = case.name + level
            target = "--target=wasm32-unknown-unknown"
            objects = []
            sources = [case.with_suffix(".t")]
            sources.extend(case.parent / ref for ref in oracle.get("reference_sources", []))
            for n, file in enumerate(sources):
                out = f"{name}-{n}.o"
                command(out, [*base, target, "-x", "c++", "-c", file, "-o", out], out)
                objects.append(out)
            exports = sorted({"--export=" + call["export"] for call in oracle["calls"]})
            out = name + ".wasm"
            command(out, [compiler, target, *exports, *objects, "-o", out], out)
            command(name + ".calls", [node, "-e", WASM_CALLS, out, json.dumps(oracle["calls"])])

    # The actual object reader must reject a truncated linking section.
    (directory / "damaged.o").write_bytes((directory / objects[0]).read_bytes()[:-1])
    command("damaged", [compiler, target, *exports, "damaged.o", "-o", "bad.wasm"], expected=1)
    message = "Wasm object length exceeds its enclosing section"
    if message not in results["damaged"]["stderr"] or (directory / "bad.wasm").exists():
        raise RuntimeError(results["damaged"])
    return results


def check_headers(cxx):
    # Compile each header as the first include and inspect the compiler's
    # actual dependencies. A successful build alone permits accidental leaks.
    layers = {
        "native/x86/assembler.h": ("native/mir/mir.h", "mir_model.h", "lowir/program.h"),
        "native/object/host_unwind.h": ("native/x86/emitter.h", "native/mir/mir.h", "lowir/program.h"),
        "wasm/mir.h": ("lowir_model.h", "lowir/program.h"),
        "wasm/object.h": ("wasm/module.h", "wasm/encoder.h", "backend/options.h", "lowir/program.h"),
        "wasm/module.h": ("wasm/encoder.h", "backend/options.h"),
        "lower/program_lowering.h": ("lowir/builder.h", "lowir/text_writer.h"),
        "lower/function_lowering.h": ("lowir/text_writer.h",),
    }
    includes = {}
    with tempfile.TemporaryDirectory() as path:
        for header, excluded in layers.items():
            depfile = Path(path) / (Path(header).name + ".d")
            command = [cxx, "-std=gnu++23", "-Idev/src", "-fsyntax-only", "-x", "c++",
                       "-MMD", "-MF", depfile, "-MT", "probe", "-"]
            subprocess.run(command, cwd=ROOT, input=f'#include "{header}"\n', text=True, check=True)
            deps = {Path(name).as_posix() for name in shlex.split(depfile.read_text().replace("\\\n", " "))[1:]}
            leaks = sorted(name for name in excluded if "dev/src/" + name in deps)
            if "dev/src/" + header not in deps or leaks:
                raise RuntimeError(f"{header} missing from dependency report or pulled in {leaks}")
            includes[header] = len(deps)
    return includes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--headers-cxx", default="clang++", help="host C++ compiler with -MMD support")
    parser.add_argument("--before", type=Path)
    parser.add_argument("--after", type=Path)
    parser.add_argument("--apple-arm64", action="store_true", help="link and execute on an Apple Silicon Mac")
    parser.add_argument("--node", default="node")
    args = parser.parse_args()
    if bool(args.before) != bool(args.after) or (args.apple_arm64 and not args.before):
        parser.error("the behavior comparison requires both --before and --after")
    headers = check_headers(args.headers_cxx)
    if not args.before:
        print(json.dumps({"headerInputCounts": headers}, indent=2))
        return
    outputs = []
    for compiler in (args.before, args.after):
        with tempfile.TemporaryDirectory() as directory:
            outputs.append(check(compiler.resolve(strict=True), Path(directory), args.apple_arm64, args.node))
    changed = [name for name, row in outputs[0].items() if outputs[1].get(name) != row]
    if changed:
        raise RuntimeError("different compiler results for " + ", ".join(changed))
    print(json.dumps({"appleArm64": args.apple_arm64, "actionsPerCompiler": len(outputs[0]),
                      "headerInputCounts": headers, "matching": outputs[0]}, indent=2))


if __name__ == "__main__":
    main()
