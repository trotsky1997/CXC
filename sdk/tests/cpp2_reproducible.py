#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Seal two real CX builds: compare the entire SDK and retain both receipts.

Inputs are unmodified successful CX capture records with command, cwd,
stdout and cxBefore/cxAfter. This deliberately runs no replacement compiler.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import stat
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tree(root):
    result = {}
    for p in sorted(root.rglob("*")):
        name = p.relative_to(root).as_posix()
        if p.is_symlink():
            result[name] = dict(kind="link", target=p.readlink().as_posix())
        elif p.is_file():
            result[name] = dict(kind="file", sha256=sha(p), mode=stat.S_IMODE(p.stat().st_mode))
        else:
            result[name] = dict(kind="directory", mode=stat.S_IMODE(p.stat().st_mode))
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--build-a", type=Path, required=True)
    ap.add_argument("--build-b", type=Path, required=True)
    ap.add_argument("--prefix", type=Path, required=True, help="frozen SDK copied to two new snapshots")
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--json", type=Path, required=True)
    opt = ap.parse_args()
    api = runpy.run_path(str(ROOT / "sdk/cpp2_component.py"))
    describe = runpy.run_path(str(ROOT / "sdk/describe_sdk.py"))["describe"]
    hosted = runpy.run_path(str(ROOT / "sdk/bootstrap.py"))["hosted_inputs"]
    opt.work.mkdir(parents=True, exist_ok=True)
    arena = Path(tempfile.mkdtemp(prefix="cpp2-reproducible-", dir=opt.work)).resolve()
    prefix = opt.prefix.resolve(strict=True)
    frozen = tree(prefix)
    checks, receipts, snapshots = [], [], []
    def check(name, ok):
        checks.append(dict(name=name, ok=bool(ok)))
        if not ok:
            print("FAILED", name, flush=True)
    for name, record_path in (("A", opt.build_a), ("B", opt.build_b)):
        record = json.loads(record_path.read_bytes())
        assert record["exitCode"] == 0 and record["cxBefore"] == record["cxAfter"]
        report = json.loads(record["stdout"])
        unit, = [u for u in report["units"] if u["package"] == "cxc-cpp2"]
        invocation = record["command"]
        receipt = api["workspace_receipt"](report, Path(invocation[0]), Path(unit["arguments"][0]),
                   Path(record["cwd"]), record["cxBefore"], invocation)
        path = arena / ("receipt-" + name + ".json")
        path.write_text(json.dumps(receipt, sort_keys=True, indent=2) + "\n", encoding="utf-8")
        snapshot = arena / ("sdk-" + name)
        shutil.copytree(prefix, snapshot, symlinks=True)
        api["install"](snapshot, Path(receipt["product"]["path"]), "windows" if prefix.joinpath("bin/cxc.exe").is_file() else "linux", receipt)
        describe(snapshot)
        api["verify"](snapshot, current=True)
        hosted(snapshot)
        receipts.append(dict(path=str(path), sha256=sha(path), receipt=receipt))
        snapshots.append(snapshot)
        check(name + " actual tools/source/object/product validated", True)
    check("different actual CX producers retained", receipts[0]["receipt"]["tools"]["cx"]["sha256"] != receipts[1]["receipt"]["tools"]["cx"]["sha256"])
    check("two distinct external receipts preserved", receipts[0]["sha256"] != receipts[1]["sha256"] and all(Path(r["path"]).is_file() for r in receipts))
    check("same program from both producers", receipts[0]["receipt"]["product"]["sha256"] == receipts[1]["receipt"]["product"]["sha256"])
    a, b = map(tree, snapshots)
    differences = sorted(n for n in a.keys() | b.keys() if a.get(n) != b.get(n))
    check("entire SDK tree identical without path exclusions", not differences)
    check("component manifest byte identical", (snapshots[0] / api["MANIFEST"]).read_bytes() == (snapshots[1] / api["MANIFEST"]).read_bytes())
    check("primary SDK manifest byte identical", (snapshots[0] / "share/cxc/sdk.json").read_bytes() == (snapshots[1] / "share/cxc/sdk.json").read_bytes())
    def reject(name, change):
        receipt = copy.deepcopy(receipts[0]["receipt"])
        change(receipt)
        try:
            api["validate_receipt"](receipt, Path(receipt["product"]["path"]))
            ok = False
        except (ValueError, OSError, KeyError, TypeError):
            ok = True
        check(name, ok)
    reject("changed CX producer rejected", lambda r: r["tools"]["cx"].update(sha256="0" * 64))
    reject("changed compiler producer rejected", lambda r: r["tools"]["compiler"].update(sha256="0" * 64))
    reject("changed frontend rejected", lambda r: r["tools"]["frontend"].update(sha256="0" * 64))
    reject("changed target object rejected", lambda r: r["object"].update(sha256="0" * 64))
    reject("changed product rejected", lambda r: r["product"].update(sha256="0" * 64))
    reject("changed source rejected", lambda r: r["source"].update(sha256="0" * 64))
    reject("wrong dialect rejected", lambda r: r["commands"]["compile"].__setitem__(r["commands"]["compile"].index("-std=c++29"), "-std=c++23"))
    reject("missing object link rejected", lambda r: r["commands"]["link"].remove(r["object"]["path"]))
    reject("another CX invocation rejected", lambda r: r["commands"]["invocation"].__setitem__(0, r["tools"]["compiler"]["path"]))
    manifest = snapshots[0] / api["MANIFEST"]
    original = manifest.read_bytes()
    doc = json.loads(original)
    doc["build"]["compilerSha256"] = receipts[0]["receipt"]["tools"]["compiler"]["sha256"]
    manifest.write_text(json.dumps(doc))
    try:
        api["verify"](snapshots[0], current=True)
        ok = False
    except ValueError:
        ok = True
    check("producer metadata in canonical payload rejected", ok)
    manifest.write_bytes(original)
    primary = snapshots[0] / "share/cxc/sdk.json"
    original_primary = primary.read_bytes()
    doc = json.loads(original_primary)
    doc["files"][api["MANIFEST"]] = "0" * 64
    primary.write_text(json.dumps(doc))
    try:
        hosted(snapshots[0])
        ok = False
    except ValueError:
        ok = True
    check("primary SDK component binding tamper rejected", ok)
    primary.write_bytes(original_primary)
    check("frozen input SDK unchanged", tree(prefix) == frozen)
    check("both SDK trees still identical after negative cases", tree(snapshots[0]) == tree(snapshots[1]))
    expected_profile = tuple(api["PROFILE"])
    detached = api["payload_recipe"]()
    detached["flags"].clear()
    check("caller mutation cannot change the canonical recipe", tuple(api["payload_recipe"]()["flags"]) == expected_profile)
    result = dict(schema="cxc.cpp2.reproducible.tests.v1", arena=str(arena), checks=checks,
                  passed=sum(c["ok"] for c in checks), total=len(checks), receipts=receipts,
                  snapshots=list(map(str, snapshots)), treeEntries=len(a), differences=differences,
                  sdkManifestSha256=sha(primary), componentManifestSha256=sha(manifest))
    opt.json.parent.mkdir(parents=True, exist_ok=True)
    opt.json.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(str(result["passed"]) + "/" + str(result["total"]), flush=True)
    return int(result["passed"] != result["total"])


if __name__ == "__main__":
    raise SystemExit(main())
