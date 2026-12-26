#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Read actual own-source inventory; observe three distinct required Strict actions."""
import argparse, concurrent.futures, json, re, subprocess, time
from pathlib import Path

SELECTED = {
    "sema/constant_floating": "dev/src/sema/constant_floating.cpp",
    "native/object/elf_object_writer": "dev/src/native/object/elf_object_writer.cpp",
    "opt/cfg_cleanup": "dev/src/opt/cfg_cleanup.cpp",
}

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--prior-receipt", type=Path, required=True)
    p.add_argument("--compiler", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--strace", default="strace")
    a = p.parse_args()
    prior = json.loads(a.prior_receipt.read_text())
    root = Path(prior["sourceRoot"]).resolve(strict=True)
    driver = a.compiler.resolve(strict=True)
    assert driver == Path(prior["seedCompiler"]).resolve(strict=True)
    assert prior["schema"] == "cxc.native-self-bootstrap.v1" and prior["status"] == "blocked"
    assert prior["sdkComponent"] == "freestanding-runtime"
    assert prior["generation1"]["attempted"] == 1 and prior["generation1"]["accepted"] == 0
    old = prior["generation1"]["actions"][0]
    assert old["id"] == "entry/cxc" and old["rc"] != 0 and old["objectBytes"] == 0
    assert old["argv"][0] == str(driver) and "--strict" in old["argv"]
    assert "--sdk-component=freestanding-runtime" in old["argv"] and "-ffreestanding" in old["argv"]
    inventory = {row["id"]: row for row in prior["sourceInventory"]}
    assert len(inventory) == prior["sourceCount"]
    cwd = Path(old["cwd"]).resolve(strict=True)
    assert cwd == root/"dev"
    d = a.directory.resolve()
    d.mkdir(parents=True, exist_ok=False)

    def observe(item):
        key, rel = item
        row = inventory[key]
        assert row["relative"] == rel
        src = Path(row["source"]).resolve(strict=True)
        assert src == root/rel and src.stat().st_size == row["sourceBytes"]
        assert src != Path(old["source"])
        work = d/key.replace("/", "-")
        work.mkdir()
        obj = work/"unit.obj"
        safety = work/"safety.jsonl"
        diag = work/"diagnostics.json"
        deps = work/"dependencies.json"
        cmd = []
        for x in old["argv"]:
            if x.startswith("--safety-report="):
                cmd.append("--safety-report="+str(safety))
            elif x.startswith("--diagnostic-facts="):
                cmd.append("--diagnostic-facts="+str(diag))
            elif x.startswith("--dependency-facts="):
                cmd.append("--dependency-facts="+str(deps))
            elif x == old["source"]:
                cmd.extend(row["flags"])
                cmd.append(str(src))
            elif x == old["object"]:
                cmd.append(str(obj))
            else:
                cmd.append(x)
        assert cmd.count("-c") == 1 and cmd.count(str(src)) == 1 and cmd.count(str(obj)) == 1
        assert old["source"] not in cmd and old["object"] not in cmd
        trace = work/"actual.trace"
        start = time.monotonic_ns()
        proc = subprocess.run([a.strace, "-f", "-qq", "-e", "trace=execve,execveat,connect",
                               "-s", "16384", "-o", str(trace), *cmd],
                              cwd=cwd, capture_output=True, timeout=120)
        elapsed = time.monotonic_ns()-start
        (work/"compile.stdout").write_bytes(proc.stdout)
        (work/"compile.stderr").write_bytes(proc.stderr)
        (work/"compile.exit").write_text(str(proc.returncode)+"\n")
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actual = {
            "row": row, "argv": cmd, "cwd": str(cwd), "rc": proc.returncode,
            "elapsedNs": elapsed, "executed": executed, "objectExists": obj.is_file(),
            "objectBytes": obj.stat().st_size if obj.is_file() else 0,
            "diagnostics": json.loads(diag.read_text()) if diag.is_file() else None,
            "nativeCompiles": 1, "nativeLinks": 0, "targetInvoked": False,
            "fullProductAccepted": False,
        }
        if safety.is_file():
            rows = [json.loads(line) for line in safety.read_text().splitlines() if line.strip()]
            actual["safetySummary"] = next((x for x in reversed(rows) if x.get("kind")=="summary"), None)
        if deps.is_file():
            actual["dependencies"] = json.loads(deps.read_text())
        (work/"observation.json").write_text(json.dumps(actual,indent=2)+"\n")
        assert executed == [str(driver)] and "execveat(" not in raw and "connect(" not in raw
        assert actual["diagnostics"] and actual["diagnostics"]["complete"]
        if proc.returncode == 0:
            assert obj.is_file() and obj.read_bytes()[:4] == b"\x7fELF"
            assert actual["diagnostics"]["accepted"] and actual.get("safetySummary",{}).get("accepted")
        else:
            assert proc.returncode == 1 and not obj.exists() and not actual["diagnostics"]["accepted"]
        return actual

    started = time.monotonic_ns()
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        results = list(pool.map(observe, SELECTED.items()))
    report = {
        "schema":"cxc.native-required-tu-frontier.v1",
        "priorReceipt":str(a.prior_receipt.resolve()),"sourceRoot":str(root),
        "compiler":str(driver),"inventoryCount":len(inventory),
        "actions":results,"nativeCompiles":len(results),"nativeLinks":0,
        "targetInvoked":False,"fullProductAccepted":False,
        "elapsedNs":time.monotonic_ns()-started,
    }
    (d/"observation.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps({k:v for k,v in report.items() if k!="actions"}))
    for x in results:
        print(x["row"]["id"],x["rc"],x["elapsedNs"],x["objectBytes"],
              x["diagnostics"]["diagnostics"])

if __name__ == "__main__":
    main()
