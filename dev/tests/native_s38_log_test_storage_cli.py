#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native Strict log sequence/test counter storage, no dynamic logger/runner proof."""
import argparse,json,subprocess,time,tempfile
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--sysroot",type=Path)
    p.add_argument("--cx-include",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True);evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    samples=Path(__file__).resolve().parent/"fixtures/native_log_test_storage"
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
    if a.sysroot:base.append("--sysroot="+str(a.sysroot.resolve(strict=True)))
    include=a.cx_include.resolve(strict=True)
    assert (include/"cx/logging/log_storage.hpp").is_file() and (include/"cx/test/native_test_storage.hpp").is_file()
    observed={}
    with tempfile.TemporaryDirectory(dir=evidence,prefix="array-") as work:
        d=Path(work)
        def run(label,cmd,expected=0,reject=False):
            t=time.monotonic_ns();r=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=60);elapsed=time.monotonic_ns()-t
            (evidence/(label+".stdout")).write_bytes(r.stdout);(evidence/(label+".stderr")).write_bytes(r.stderr)
            observed[label]={"rc":r.returncode,"elapsed_ns":elapsed}
            if reject:assert 0<r.returncode<126,(label,r.stderr,r.stdout)
            else:assert r.returncode==expected,(label,r.stderr,r.stdout)
        def build(sample,code=None,unsupported=None,line=None):
            src=d/(sample+".cpp");src.write_bytes((samples/src.name).read_bytes())
            obj=d/(sample+".obj");facts=d/(sample+".jsonl")
            run(sample,[*base,"-I"+str(include),"--strict","--safety-report="+str(facts),"-c",src,"-o",obj],reject=bool(code))
            rows=[json.loads(line) for line in facts.read_text().splitlines()]
            policy=next(r for r in rows if r["kind"]=="policy");summary=next(r for r in rows if r["kind"]=="summary")
            assert policy["coreArrayScope"]=="native-core-fixed-array-v1"
            assert policy["coreByteScope"]=="native-core-byte-array-v1"
            observed[sample]["summary"]=summary
            if code:
                assert not summary["accepted"] and not obj.exists(),(sample,rows)
                diagnostic=next((r for r in rows if r.get("kind")=="diagnostic" and r.get("code")==code and r.get("unsupported") is unsupported and r.get("line")==line),None)
                assert diagnostic is not None,(sample,rows)
                observed[sample]["diagnostic"]=diagnostic
                return
            assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"] and summary["validatedLowIR"] and summary["validatedMachine"]
            assert tuple(summary[k] for k in ("arrayAliasChecks","arrayLayoutChecks","arrayLifetimeChecks","arrayBoundsChecks","arrayReadChecks","arrayWriteChecks","arrayPhysicalRegions"))==(2,2,2,6,4,2,8),summary
            assert summary["objectMemoryRegions"]==8 and summary["objectFieldWrites"]==10 and summary["objectFieldReads"]==4
            assert summary["bytePhysicalRegions"]==0
            observed[sample]["objectBytes"]=obj.stat().st_size
            exe=d/(sample+".exe");linkfacts=d/(sample+".link.json")
            run(sample+"-link",[*base,"--linker=cxclinker","--link-facts",linkfacts,obj,"-o",exe])
            proof=json.loads(linkfacts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"] and proof["executableBytes"]==exe.stat().st_size
            observed[sample+"-link"]["proof"]=proof
            run(sample+"-execute",[exe],expected=42)
        build("valid")
        build("upper","CX3001",False,4)
        build("lower","CX3001",False,4)
        build("dynamic","CX3003",True,4)
        build("partial","CXN0001",True,3)
        build("escape","CX2004",False,4)
        build("log_upper","CX3001",False,4)
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S38_LOG_TEST_STORAGE_PASS",len(observed))
if __name__=="__main__":main()
