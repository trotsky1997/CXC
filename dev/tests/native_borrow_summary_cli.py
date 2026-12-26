# SPDX-License-Identifier: Apache-2.0
"""Actual group-only Native Strict readonly borrow transfers and controlled rejection."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    a=p.parse_args()
    compiler=a.compiler.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixtures=Path(__file__).resolve().parent/"fixtures/native_borrow_summary"
    observations={}
    with tempfile.TemporaryDirectory(prefix="strict-borrow-",dir=evidence) as tmp:
        d=Path(tmp)
        prior=d/"prior.cpp";prior.write_bytes((fixtures/prior.name).read_bytes())
        base=[str(compiler),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
        def run(name,cmd,expected=0,negative=False):
            start=time.monotonic_ns()
            q=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(q.stdout)
            (evidence/(name+".stderr")).write_bytes(q.stderr)
            if negative:assert 0<q.returncode<126,(name,q.returncode,q.stderr,q.stdout)
            else:assert q.returncode==expected,(name,q.returncode,q.stderr,q.stdout)
            observations[name]={"rc":q.returncode,"elapsed_ns":elapsed}
            print(f"{name} PASS rc={q.returncode} elapsed_ns={elapsed}")
            return q
        def compile_group(name,counts=None,code=None,line=None):
            source=d/(name+".cpp");source.write_bytes((fixtures/source.name).read_bytes())
            obj=d/(name+".o");report=d/(name+".jsonl");ownership=d/(name+".ownership.json")
            q=run(name,[*base,"--strict-program","--strict","-c",prior,source,"-o",obj,
                   "--safety-report="+str(report),"--ownership-facts="+str(ownership)],negative=code is not None)
            if code:
                assert not obj.exists() and not ownership.exists(),(name,q.stderr)
                assert code in q.stderr.decode(errors="replace") and f"{source.name}:{line}:" in q.stderr.decode(errors="replace"),(name,q.stderr)
                if report.exists():
                    diagnostics=[json.loads(x) for x in report.read_text().splitlines()]
                    events=[e for e in diagnostics if e.get("kind")=="diagnostic"]
                    assert any(e.get("code")==code and Path(e.get("file","")).name==source.name and e.get("line")==line for e in events),events
                    observations[name]["report"]=diagnostics
                return
            assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and ownership.is_file(),name
            facts=json.loads(ownership.read_text())
            assert facts["accepted"],facts
            work=facts["work"]
            assert (work["borrowParameterChecks"],work["borrowArgumentChecks"],
                    work["borrowForwardChecks"],work["borrowReadChecks"])==counts,facts
            observations[name]["ownership"]=facts
            rows=[json.loads(x) for x in report.read_text().splitlines()]
            summary=next(e for e in reversed(rows) if e["kind"]=="summary")
            assert summary["accepted"] and summary["unsafe"]==summary["errors"]==0 and summary["validatedABI"] and summary["validatedObject"] and summary["validatedMachine"],summary
            observations[name]["summary"]=summary
            exe=d/name
            run(name+"-link",[*base,"--linker=cxclinker",obj,"-o",exe])
            run(name+"-run",[exe],expected=42)
        for name,counts in (("direct",(1,1,0,1)),("forward",(2,2,1,1)),
                            ("repeated",(1,2,0,1)),("mixed",(2,2,0,2))):
            compile_group(name,counts)
        for name,code,line in (("temporary","CXN0001",2),("mutable-owner","CXN0001",4),
             ("self-init","CXN0001",3),("mutable-parameter","CXN0001",1),
             ("local-escape","CX2004",3),("parameter-return","CXN0001",2),
             ("recursive","CXN0001",2),("external","CXN0001",4),
             ("address-escape","CXN0001",2)):
            compile_group(name,code=code,line=line)
    (evidence/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("NATIVE_BORROW_SUMMARY_CLI_PASS cases="+str(len(observations)))
if __name__=="__main__":
    main()
