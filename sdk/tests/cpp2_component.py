#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reject modified built-in Cpp2 SDK/source inputs without running the helper."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--prefix", type=Path, required=True)
    ap.add_argument("--json", type=Path, required=True)
    opt = ap.parse_args()
    prefix = opt.prefix.resolve(strict=True)
    api = runpy.run_path(str(ROOT / "sdk/cpp2_component.py"))
    files = api["verify"](prefix, current=True)
    sdk = json.loads((prefix / "share/cxc/sdk.json").read_bytes())
    checks = []
    def check(name, ok):
        checks.append(dict(name=name, ok=bool(ok)))
        if not ok:
            print("FAILED", name, flush=True)
    check("primary SDK seals every frontend file and manifest", all(sdk["files"].get(n) == digest for n, digest in files.items()))
    original_pins = {n: hashlib.sha256((prefix / n).read_bytes()).hexdigest() for n in files}
    with tempfile.TemporaryDirectory(prefix="cxc-cpp2-inventory-") as td:
        folder = Path(td)
        def clone(name):
            result = folder / name
            for n in files:
                p = result / n
                p.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(prefix / n, p)
            return result
        def rejected(name, modify):
            subject = clone(name)
            modify(subject)
            try:
                api["verify"](subject, current=True)
                ok = False
            except (ValueError, OSError, TypeError):
                ok = True
            check(name, ok)
        rejected("changed executable", lambda p: (p / api["executable"](sdk["host"])).write_bytes(b"changed"))
        rejected("changed support header", lambda p: (p / (api["INCLUDE"] + "/cpp2util.h")).write_bytes(b"changed"))
        rejected("missing license", lambda p: (p / api["LICENSE"]).unlink())
        def manifest_change(p, change):
            path = p / api["MANIFEST"]
            doc = json.loads(path.read_bytes())
            change(doc)
            path.write_text(json.dumps(doc))
        rejected("changed source revision", lambda p: manifest_change(p, lambda d: d.update(revision="0" * 40)))
        rejected("missing executable record", lambda p: manifest_change(p, lambda d: d["files"].pop(d["executable"])))
        rejected("extra parent traversal record", lambda p: manifest_change(p, lambda d: d["files"].update({"../outside": "0" * 64})))
        rejected("absolute helper path", lambda p: manifest_change(p, lambda d: d.update(executable="/bin/cppfront")))
        rejected("changed CXC version", lambda p: manifest_change(p, lambda d: d.update(version="0.0.0")))
        if hasattr(Path, "symlink_to"):
            def linked(p):
                target = p / (api["INCLUDE"] + "/cpp2util.h")
                target.unlink()
                target.symlink_to(prefix / (api["INCLUDE"] + "/cpp2util.h"))
            rejected("linked support header", linked)
        source = folder / "source"
        shutil.copytree(ROOT / "sdk/frontends/cpp2", source)
        globals_ = api["sources"].__globals__
        original = globals_["SOURCE"]
        globals_["SOURCE"] = source
        try:
            api["sources"]()
            check("copied verified source usable offline", True)
            h2 = source / "include/cpp2taylor.h2"
            h2.write_bytes(h2.read_bytes() + b"\n")
            try:
                api["sources"]()
                ok = False
            except ValueError:
                ok = True
            check("Cpp2 h2 source mutation detected", ok)
        finally:
            globals_["SOURCE"] = original
    check("installed SDK never modified", all(hashlib.sha256((prefix / n).read_bytes()).hexdigest() == digest for n, digest in original_pins.items()))
    report = dict(schema="cxc.cpp2-component.tests.v1", prefix=str(prefix), files=original_pins,
                  checks=checks, passed=sum(c["ok"] for c in checks), total=len(checks))
    opt.json.parent.mkdir(parents=True, exist_ok=True)
    opt.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(str(report["passed"]) + "/" + str(report["total"]), flush=True)
    return int(report["passed"] != report["total"])


if __name__ == "__main__":
    raise SystemExit(main())
