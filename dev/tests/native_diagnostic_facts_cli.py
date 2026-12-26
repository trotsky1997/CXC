# SPDX-License-Identifier: Apache-2.0
"""Actual production Native source/Strict diagnostics, not stderr reconstruction."""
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
    cxc=a.compiler.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixtures=Path(__file__).resolve().parent/"fixtures/native_diagnostic_facts"
    observations={}
    with tempfile.TemporaryDirectory(prefix="diagnostics-",dir=evidence) as tmp:
        d=Path(tmp)
        base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","-c"]
        def invoke(name,fixture=None,flags=(),good=False):
            source=d/((fixture or name)+".cpp")
            if not source.exists():source.write_bytes((fixtures/source.name).read_bytes())
            obj=d/(name+".o");diag=d/(name+".json")
            start=time.monotonic_ns()
            q=subprocess.run([*base,*flags,str(source),"-o",str(obj),"--diagnostic-facts="+str(diag)],
                             cwd=d,capture_output=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(q.stdout);(evidence/(name+".stderr")).write_bytes(q.stderr)
            assert (q.returncode==0)==good and 0<=q.returncode<126,(name,q.returncode,q.stderr,q.stdout)
            assert obj.exists()==good and diag.is_file(),(name,q.stderr,obj.exists(),diag.exists())
            if good:assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
            raw=diag.read_bytes();report=json.loads(raw)
            assert report["schema"]=="cxc.native-diagnostic-facts.v1" and report["scope"]=="native-production-diagnostics-v1",report
            assert report["frontend"]=="CXCfronted" and report["target"]=="linux-x64",report
            assert report["accepted"]==good and report["complete"] and report["omittedDiagnostics"]==0,report
            assert report["diagnosticCount"]==len(report["diagnostics"]),report
            assert report["source"]==str(source),report
            observations[name]={"rc":q.returncode,"elapsed_ns":elapsed,"report":report}
            print(f"{name} PASS rc={q.returncode} diagnostics={report['diagnosticCount']} elapsed_ns={elapsed}")
            return report,raw,q.stderr.decode(errors="replace")
        def single(report,stage,severity,line=None,code=None):
            assert len(report["diagnostics"])==1,report
            event=report["diagnostics"][0]
            assert event["stage"]==stage and event["severity"]==severity and event["code"]==code,event
            assert event["message"],event
            if line is not None:
                loc=event["location"]
                assert loc and loc["line"]==line and loc["column"]>=1 and loc["columnUnit"]=="byte",event
            return event
        clean,_,_=invoke("clean",good=True)
        assert clean["diagnosticCount"]==clean["locationQueries"]==clean["rangeQueries"]==0,clean
        warning,first,stderr=invoke("warning",good=True)
        w=single(warning,"preprocess","warning",1)
        assert 'deliberate "quoted" message' in w["message"] and w["message"] in stderr,w
        repeated,second,_=invoke("warning-repeat","warning",good=True)
        assert first==second,("diagnostic document is not deterministic",warning,repeated)
        suppressed,_,_=invoke("warning-suppressed","warning",flags=("-w",),good=True)
        assert suppressed["diagnosticCount"]==suppressed["locationQueries"]==0,suppressed
        promoted,_,_=invoke("warning-promoted","warning",flags=("-Werror",))
        single(promoted,"preprocess","error",1)
        preproc,_,stderr=invoke("preprocess-error")
        e=single(preproc,"preprocess","error",1)
        assert 'deliberate "quoted" failure' in e["message"] and e["message"] in stderr,e
        missing,_,_=invoke("missing-header")
        single(missing,"preprocess","error",1)
        lex,_,_=invoke("lex-error")
        e=single(lex,"lex","error",1)
        assert e["location"]["column"]==1 and e["range"] is None and "unterminated block comment" in e["message"],e
        parse,_,_=invoke("parse-error")
        single(parse,"parse","error",1)
        sem,_,stderr=invoke("semantic-error")
        e=single(sem,"semantic","error",1)
        assert e["location"]["column"]==21,e
        assert e["message"] in stderr,e
        extent=e["range"]
        assert extent and extent["source"]=="written-token" and extent["endInclusive"] is True,extent
        assert extent["start"]["column"]==21 and extent["end"]["column"]==31,extent
        mapped,_,_=invoke("line-map-error")
        e=single(mapped,"semantic","error",71)
        assert e["location"]["file"]=="reported-name.cpp" and e["range"] is None,e
        macro,_,_=invoke("macro-error")
        e=single(macro,"semantic","error")
        assert e["location"] is not None and e["range"] is None,e
        strict,_,_=invoke("strict-uninit",flags=("--strict",))
        e=single(strict,"strict","error",1,"CXN1003")
        assert e["range"] is None and "uninitialized" in e["message"],e
    (evidence/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("NATIVE_DIAGNOSTIC_FACTS_CLI_PASS cases="+str(len(observations)))
if __name__=="__main__":
    main()
