#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile real Cpp2 UFCS output with CXC Strict, including both ABI directions.

An explicit frontend is accepted only by this development regression. Released
SDKs supply the built-in frontend relative to the selected CXC executable.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--cxc", type=Path, required=True)
    ap.add_argument("--cppfront", type=Path)
    ap.add_argument("--include", type=Path)
    ap.add_argument("--json", type=Path, required=True)
    opt = ap.parse_args()
    cxc = opt.cxc.resolve(strict=True)
    root = cxc.parent.parent
    frontend = (opt.cppfront or root / "libexec/cxc" / ("cppfront.exe" if cxc.suffix == ".exe" else "cppfront")).resolve(strict=True)
    include = (opt.include or root / "include/cxc/cpp2").resolve(strict=True)
    pins = {str(p): digest(p) for p in (cxc, frontend, include / "cpp2util.h")}
    sources = {
        "api.hpp": '#pragma once\n#include <optional>\nusing R=std::optional<int&>;\nint native_value(int);\n',
        "provider.cpp2": '#include "api.hpp"\ncpp_put: (inout d: R, inout s: int) = { _ = d.emplace(s); }\ncpp_call: (x: int) -> int = { return native_value(x); }\n',
        "main.cpp": '#include "provider.cpp"\nR rebound(int& n){int local=1;R r(local);cpp_put(r,n);return r;}\nint main(){int n=42;R r=rebound(n);if(!r)return 1;return *r==42 && cpp_call(n)==42 ? 0 : 2;}\n',
        "native.cpp": '#include "api.hpp"\nint native_value(int n){return n;}\n',
        "escape.cpp": '#include "provider.cpp"\nR invalid(int& n){int local=1;R r(n);cpp_put(r,local);return r;}\n',
        "expired.cpp": '#include "provider.cpp"\nint invalid(int& n){R r(n);cpp_put(r,n);r.reset();return *r;}\n',
    }
    rows = []
    checks = []
    opt.json.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cxc-cpp2-forwarding-") as td:
        folder = Path(td)
        for name, body in sources.items():
            (folder / name).write_text(body, encoding="utf-8")

        def run(args):
            r = subprocess.run([str(v) for v in args], cwd=folder, capture_output=True,
                               encoding="utf-8", errors="replace", timeout=240)
            rows.append(dict(argv=[str(v) for v in args], exitCode=r.returncode,
                             stdout=r.stdout, stderr=r.stderr))
            return r

        r = run([frontend, "-quiet", "-cx-map", "provider.cpp2"])
        checks.append(dict(name="translate standard C++", ok=r.returncode == 0))
        generated = folder / "provider.cpp"
        if generated.is_file():
            sources["provider.cpp"] = generated.read_text(encoding="utf-8")
            args = [cxc, "-std=c++29", "--strict", "-fdiagnostics-color=never", "-isystem", include]
            exe = folder / ("subject.exe" if cxc.suffix == ".exe" else "subject")
            r = run([*args, "main.cpp", "native.cpp", "-o", exe])
            checks.append(dict(name="generated forwarding and native ABI compile", ok=r.returncode == 0))
            if r.returncode == 0:
                r = run([exe])
                checks.append(dict(name="Cpp2 to native and native to Cpp2 runtime", ok=r.returncode == 0))
            for name, code in (("escape.cpp", "CX2004"), ("expired.cpp", "CX2005")):
                r = run([*args, "-fsyntax-only", name])
                checks.append(dict(name=name, ok=r.returncode != 0 and ("[" + code + "]") in r.stderr
                                   and "internal compiler error" not in r.stderr.lower()))
    checks.append(dict(name="tool inputs unchanged", ok=all(digest(Path(p)) == sha for p, sha in pins.items())))
    report = dict(schema="cxc.cpp2-forwarding.tests.v1", tools=pins, sources=sources,
                  checks=checks, passed=sum(c["ok"] for c in checks), total=len(checks), responses=rows)
    opt.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(str(report["passed"]) + "/" + str(report["total"]), flush=True)
    return int(not all(c["ok"] for c in checks))


if __name__ == "__main__":
    raise SystemExit(main())
