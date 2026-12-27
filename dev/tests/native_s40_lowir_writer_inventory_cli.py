#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual no-action Make expansion of the four LowIR writer/policy roles."""
import argparse,json,re,subprocess,time
from pathlib import Path

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory",type=Path,required=True)
    parser.add_argument("--retained",type=Path,help="Verify actual prior Make output without executing again")
    a=parser.parse_args();repo=Path(__file__).resolve().parents[2]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    roles=("gpu_compile/lowir_facts","gpu_compile/lowir_facts_json",
           "gpu_compile/native_strict_lifetime_policy","gpu_compile/native_strict_stack_epoch_policy")
    manifest=(repo/"sdk/packages/libcxc/cx.toml").read_text()
    for role in roles:
        assert manifest.count('"dev/src/'+role+'.cpp"')==1
    rule=".PHONY: s40-writer-role-inventory\ns40-writer-role-inventory:\n"
    role_filter=" ".join(roles)
    rule+="\t@echo 'CXC roles=$(filter "+role_filter+",$(CXC_NATIVE_SOURCE_IDS))'\n"
    rule+="\t@echo 'GPU-stage roles=$(filter "+role_filter+",$(GPU_STAGE_PRODUCT_SOURCES))'\n"
    argv=["make","--no-print-directory","-f","Makefile","-f","-","-n","s40-writer-role-inventory"]
    if a.retained:
        result=json.loads((a.retained/"observation.json").read_text())
        assert result["argv"]==argv and result["rc"]==0
        stdout=(a.retained/"make.stdout").read_bytes();stderr=(a.retained/"make.stderr").read_bytes()
        result.update(retainedActualOutput=str(a.retained.resolve()),newMakeActions=0)
    else:
        t=time.monotonic_ns()
        q=subprocess.run(argv,cwd=repo/"dev",input=rule.encode(),capture_output=True,timeout=30)
        stdout=q.stdout;stderr=q.stderr
        result={"scope":"actual-no-action-make-expansion","argv":argv,"rc":q.returncode,
            "elapsedNs":time.monotonic_ns()-t,"nativeCompiles":0,"nativeLinks":0,"gpu":False,"newMakeActions":1}
    (out/"make.stdout").write_bytes(stdout);(out/"make.stderr").write_bytes(stderr)
    (out/"observation.json").write_text(json.dumps(result,indent=2))
    assert result["rc"]==0
    rows=re.findall(r"'(CXC|GPU-stage) roles=([^']*)'",stdout.decode())
    assert len(rows)==2 and [prefix for prefix,_ in rows]==["CXC","GPU-stage"]
    for prefix,actual in rows:
        assert sorted(actual.split())==sorted(roles),(prefix,actual)
    result.update(status="accepted",roles=list(roles),realMakeInventories=2,sdkInventoryExact=True)
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0

if __name__=="__main__":raise SystemExit(main())
