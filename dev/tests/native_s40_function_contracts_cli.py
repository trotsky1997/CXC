#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run the CX contract probes and check selected Native enforce semantics on Linux x86-64."""
import argparse
import json
from pathlib import Path
import signal
import subprocess

from native_s40_check import NativeCheck, ROOT, reject_source, require

CASES = ROOT / "dev/tests/fixtures/native_function_contracts"
PRE = "int f(int x) pre(x>=0) {return x;}\nint main(){return f(0);}"
VIRTUAL = (
    "int seen=0;bool mark(int n){seen=10*seen+n;return true;}struct B{virtual int "
    "f()pre(mark(1)) post(mark(4))=0;};struct D:B{int f()override "
    "pre(mark(2))post(mark(3)){return 2;}};int call(B&b){return b.f();}int main(){D d;return "
    "call(d)!=2||seen!=1234;}"
)
IMMUTABLE = "not a modifiable lvalue"
NEGATIVE = {
    "mutable_parameter": ("void f(int x)pre(++x){}", IMMUTABLE),
    "mutable_static": ("int x;void f()pre(++x){}", IMMUTABLE),
    "mutable_result": ("int f()post(r:++r){return 1;}", IMMUTABLE),
    "mutable_local": ("void f(){int x=0;contract_assert(++x);}", IMMUTABLE),
    "unknown": ("void f()pre(missing()){}", "undeclared function name"),
    "collision": ("int f(int x)post(x:x==0){return x;}", "conflicts with a parameter"),
    "void": ("void f()post(r:r==0){}", "requires a non-void result"),
    "nested": ("int (*p)(int)pre(true);", "require a function declaration"),
    "late": ("void f();void f()pre(true){}", "require the first declaration"),
    "constexpr": ("constexpr int f(int x){contract_assert(x>0);return x;}static_assert(f(0)==0);",
                  "a contract assertion evaluated to false"),
    "template": ("template<class T>int f(T n)pre(n>0){return n;}", "unsupported contract declaration"),
    "reference": ("int f(int& n)pre(n>0){return n;}", "contracts require scalar parameters"),
}


def probe_suffixes(check, source):
    # CX writes relative names to the depfile and compiles an .o even
    # when the final link uses the selected CXC exception runtime.
    (check.work / "main.cpp").write_text(source + "\n")
    outputs = []
    for suffix in ("o", "obj"):
        name = f"main.{suffix}"
        depfile = check.work / "trial.d"
        if depfile.exists():
            depfile.unlink()
        check.run(f"compile-{suffix}", [*check.base, "-Werror", "-fdiagnostics-color=never",
                                      "-c", "main.cpp", "-o", name, "-MD", "-MF", "trial.d", "-MT", "main.o"])
        require(depfile.read_text().split() == ["main.o:", "main.cpp"], depfile.read_text())
        obj = check.work / name
        outputs.append(obj.read_bytes())
        check.link_and_run("probe-" + suffix, [obj], expected=0)
    require(outputs[0] == outputs[1], "selected Native EH differs for .o and .obj")


def violation(check, runner, index):
    label = f"violation-{index}"
    obj = check.compile_source(CASES / "violation.cpp", label, flags=[f"-DVIOLATION={index}"], course_object=True)
    image = check.work / (label + ".app")
    facts = check.work / (label + ".proof.json")
    check.run(label + "-link", [*check.base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", image])
    proof = json.loads(facts.read_text())["proof"]
    require(proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and
            proof["linker"] == "cxclinker" and proof["executableBytes"] == image.stat().st_size and
            proof["sdkSysroot"] == str(check.sysroot), "a violation test did not link internally")
    # Do not run a deliberate SIGILL as a Linux container's init process.
    prefix = [runner.resolve(strict=True)] if runner else check.runner
    process = subprocess.run([*prefix, image], cwd=check.work, env=check.env, capture_output=True, timeout=15)
    expected = signal.SIGABRT if index == 4 else signal.SIGILL
    (check.work / (label + "-run.json")).write_text(json.dumps({
        "rc": process.returncode, "stderr": process.stderr.decode(errors="replace")}) + "\n")
    require(not process.stdout and process.returncode in (-expected, 128 + expected),
            f"unexpected violation outcome for {label}: {process!r}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--violation-runner", type=Path, help="optional child runner inside a container")
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=False)
    for edition in (23, 26, 29):
        check = NativeCheck(args.compiler, args.directory / str(edition), args.runner, edition=edition)
        check.base.extend(("-nostdinc", "-nostdinc++"))
        if edition == 23:
            reject_source(check, "pre", PRE, "parse", "syntax error")
            continue
        check.base.extend(("-fcontracts", "-fcontract-evaluation-semantic=enforce"))
        probe = check.work / "catalog.cpp"
        probe.write_text((PRE if edition == 26 else VIRTUAL) + "\n")
        obj = check.compile_source(probe, course_object=True)
        check.link_and_run("catalog", [obj], expected=0)
        probe_suffixes(check, PRE if edition == 26 else VIRTUAL)
        name = "enforce" if edition == 26 else "dispatch"
        for level in (0, 2):
            tag = f"{name}-O{level}"
            obj = check.compile_source(CASES / (name + ".cpp"), tag, flags=[f"-O{level}"], course_object=True)
            check.link_and_run(tag, [obj])
        if edition == 26:
            reject_source(check, "early_virtual", VIRTUAL, "semantic", "contracts on virtual functions require C++29")
            for label, (text, diagnostic) in NEGATIVE.items():
                reject_source(check, label, text, "semantic", diagnostic)
            reject_source(check, "empty", "void f(){contract_assert();}", "parse", "syntax error")
            for number in range(1, 5):
                violation(check, args.violation_runner, number)


if __name__ == "__main__":
    main()
