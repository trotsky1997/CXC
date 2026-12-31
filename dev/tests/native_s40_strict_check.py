# SPDX-License-Identifier: Apache-2.0
"""Shared Native Strict source-header and installed-SDK checks."""
import argparse
import json
from pathlib import Path
import subprocess

from native_s40_check import ROOT, require


class StrictCheck:
    @staticmethod
    def parser(description):
        parser = argparse.ArgumentParser(description=description)
        parser.add_argument("--compiler", type=Path, required=True)
        parser.add_argument("--directory", type=Path, required=True)
        parser.add_argument("--installed", action="store_true",
                            help="Use only the SDK installed alongside bin/cxc for standard and runtime headers")
        parser.add_argument("--compiler-runner", type=Path, help="Run the compiler and internal linker via this runner")
        parser.add_argument("--runner", type=Path, help="Run the resulting Linux x64 executables only")
        return parser

    def __init__(self, description, args=None):
        if args is None:
            args = self.parser(description).parse_args()
        compiler = args.compiler.resolve(strict=True)
        self.work = args.directory.resolve()
        self.work.mkdir(parents=True, exist_ok=False)
        self.runner = [args.runner.resolve(strict=True)] if args.runner else []
        self.base = [args.compiler_runner.resolve(strict=True)] if args.compiler_runner else []
        self.base.extend([compiler, "--backend=native", "--target=linux", "--compile-device=cpu",
                          "-std=c++29", "-O0", "-nostdinc", "-nostdinc++"])
        self.sysroot = None
        if args.installed:
            self.sysroot = (compiler.parent.parent / "sysroot").resolve(strict=True)
            components = self.sysroot / "usr/lib/cxc"
            self.headers = components / "freestanding-headers/include"
            self.errno = components / "freestanding-errno/include/cx/errno.hpp"
            self.base.extend([f"--sysroot={self.sysroot}", "--sdk-component=freestanding-runtime", "-ffreestanding"])
        else:
            self.headers = ROOT / "sdk/runtime/include"
            self.errno = self.headers / "cx/errno.hpp"
            self.base.extend(["-I", ROOT / "sdk/native-minimal/include", "-I", self.headers])

    def run(self, name, command, status):
        argv = list(map(str, command))
        q = subprocess.run(argv, cwd=self.work, capture_output=True, timeout=90)
        (self.work / f"{name}.json").write_text(json.dumps({
            "argv": argv, "rc": q.returncode, "stdout": q.stdout.decode(errors="replace"),
            "stderr": q.stderr.decode(errors="replace")}, indent=2) + "\n")
        require(q.returncode == status, f"{name} returned {q.returncode}: {q.stderr[:450]!r}")

    def compile_source(self, name, source, refusal=None, prior=None, *, required=(), project_headers=()):
        if isinstance(source, str):
            path = self.work / f"{name}.cpp"
            path.write_text(source + "\n")
        else:
            path = source.resolve(strict=True)
        obj = self.work / f"{name}.o"
        report = self.work / f"{name}.safety.jsonl"
        deps = self.work / f"{name}.deps.json"
        ownership = self.work / f"{name}.ownership.json"
        extra = (["--strict-program", f"--ownership-facts={ownership}", prior] if prior else
                 [f"--dependency-facts={deps}"])
        includes = ["-I", ROOT / "dev/src"] if project_headers else []
        self.run(name, [*self.base, *includes, "--strict", f"--safety-report={report}", *extra,
                        "-c", path, "-o", obj], int(refusal is not None))
        rows = [json.loads(line) for line in report.read_text().splitlines()]
        summary = rows[-1]
        require(summary["kind"] == "summary" and summary["accepted"] == (refusal is None), name)
        diagnostics = [r for r in rows if r["kind"] == "diagnostic"]
        if refusal is not None:
            require(not obj.exists() and not ownership.exists() and summary["objectBytes"] == 0, name)
            require(any(r["code"] == "CXN0001" and r["unsupported"] and refusal in r["message"]
                        for r in diagnostics), f"{name} missing Strict refusal {refusal}")
        else:
            proof = json.loads(deps.read_text())
            inputs = {Path(i["path"]).resolve(strict=True) for i in proof["inputs"]}
            require(proof["accepted"] and proof["complete"] and proof["safety"] == "strict"
                    and proof["target"] == "linux-x64" and proof["cxxEdition"] == 29
                    and proof["source"] == str(path) and proof["object"] == str(obj)
                    and summary["objectBytes"] == proof["objectBytes"] == obj.stat().st_size
                    and {path, *project_headers, *required} <= inputs and not diagnostics, name)
            if self.sysroot:
                installed = inputs - {path, *project_headers}
                require(all(p.is_relative_to(self.sysroot) for p in installed)
                        and summary["sdkHeaderInputs"] == len(installed), f"{name} non-SDK header")
            require(all(summary[k] for k in ("validatedLowIR", "validatedABI", "validatedMachine",
                                             "validatedObject")), f"{name} incomplete physical proof")
        return obj, summary, diagnostics

    def link_and_run(self, name, obj):
        image = self.work / name
        facts = self.work / f"{name}.link.json"
        self.run(name + "-link", [*self.base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", image], 0)
        proof = json.loads(facts.read_text())["proof"]
        require(proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
                and proof["target"] == "linux-x86_64" and proof["linker"] == "cxclinker"
                and proof["executableBytes"] == image.stat().st_size, f"{name} link proof")
        if self.sysroot:
            require(proof["sdkScope"] == "native-sdk-installed-v1" and proof["sdkSysroot"] == str(self.sysroot),
                    f"{name} link SDK differs from compile SDK")
        self.run(name + "-run", [*self.runner, image], 42)
