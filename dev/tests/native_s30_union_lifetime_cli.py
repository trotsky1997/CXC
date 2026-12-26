#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual strict source alternative identity / physical region / internal executable gates."""
import argparse,json,subprocess,time,tempfile
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--sysroot",type=Path)
    a=p.parse_args();driver=a.compiler.resolve(strict=True);evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    samples=Path(__file__).resolve().parent/"fixtures/native_strict_scope"
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
    if a.sysroot:base.append("--sysroot="+str(a.sysroot.resolve(strict=True)))
    observed={}
    with tempfile.TemporaryDirectory(dir=evidence,prefix="union-") as work:
        d=Path(work)
        def run(label,cmd,expected=0,reject=False):
            t=time.monotonic_ns();r=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=60);elapsed=time.monotonic_ns()-t
            (evidence/(label+".stdout")).write_bytes(r.stdout);(evidence/(label+".stderr")).write_bytes(r.stderr)
            observed[label]={"rc":r.returncode,"elapsed_ns":elapsed}
            if reject: assert 0<r.returncode<126,(label,r.stderr,r.stdout)
            else: assert r.returncode==expected,(label,r.stderr,r.stdout)
            return r
        def build(sample,code=None,unsupported=None):
            src=d/(sample+".cpp");src.write_bytes((samples/src.name).read_bytes())
            obj=d/(sample+".obj");facts=d/(sample+".jsonl")
            run(sample,[*base,"--strict","--safety-report="+str(facts),"-c",src,"-o",obj],reject=bool(code))
            records=[json.loads(line) for line in facts.read_text().splitlines()]
            policy=next(r for r in records if r["kind"]=="policy");summary=next(r for r in records if r["kind"]=="summary")
            assert policy["coreUnionScope"]=="native-core-active-union-v1"
            observed[sample]["summary"]=summary
            if code:
                assert not summary["accepted"] and not obj.exists(),(sample,records)
                diagnostic=next((r for r in records if r.get("kind")=="diagnostic" and r.get("code")==code and r.get("unsupported") is unsupported),None)
                assert diagnostic is not None,(sample,records)
                observed[sample]["diagnostic"]=diagnostic
                return
            assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"] and summary["validatedLowIR"]
            assert summary["unionLayoutChecks"]==1 and summary["unionLifetimeChecks"]==summary["unionPhysicalRegions"]==1
            assert summary["objectMemoryRegions"]>=1 and summary["unionReadChecks"]>0
            target=d/(sample+".exe");linkfacts=d/(sample+".link.json")
            run(sample+"-link",[*base,"--linker=cxclinker","--link-facts",linkfacts,obj,"-o",target])
            proof=json.loads(linkfacts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"] and proof["executableBytes"]==target.stat().st_size
            observed[sample+"-link"]["proof"]=proof
            run(sample+"-execute",[target],expected=42)
        build("union-active-switch")
        s=observed["union-active-switch"]["summary"];assert (s["unionReadChecks"],s["unionWriteChecks"],s["unionMergeChecks"])==(2,1,0),s
        build("union-active-join")
        s=observed["union-active-join"]["summary"];assert(s["unionReadChecks"],s["unionWriteChecks"],s["unionMergeChecks"])==(1,2,1),s
        build("union-inactive-read","CXN1004",False)
        build("union-rhs-before-lifetime","CXN1004",False)
        build("union-unknown-join","CXN0001",True)
        build("union-mixed-width","CXN0001",True)
        build("object-first-byte-union","CXN0001",True)
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S30_UNION_LIFETIME_PASS",len(observed))
if __name__=="__main__":main()
