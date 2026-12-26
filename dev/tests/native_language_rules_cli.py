# SPDX-License-Identifier: Apache-2.0
"""Actual Native Strict remaining scoped language-rule checks, never execute negatives."""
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
    fixtures=Path(__file__).resolve().parent/"fixtures/native_language_rules"
    observations={}
    unknown_codes={"CXN0001","CX3005","CX3007","CX3008"}
    with tempfile.TemporaryDirectory(prefix="native-rules-",dir=evidence) as tmp:
        d=Path(tmp)
        base=[str(cxc),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
        def run(name,cmd,expected=0,negative=False):
            start=time.monotonic_ns()
            q=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=60)
            elapsed=time.monotonic_ns()-start
            (evidence/(name+".stdout")).write_bytes(q.stdout);(evidence/(name+".stderr")).write_bytes(q.stderr)
            if negative:assert 0<q.returncode<126,(name,q.returncode,q.stderr,q.stdout)
            else:assert q.returncode==expected,(name,q.returncode,q.stderr,q.stdout)
            observations[name]={"rc":q.returncode,"elapsed_ns":elapsed}
            print(f"{name} PASS rc={q.returncode} elapsed_ns={elapsed}")
            return q
        def compile_rule(name,loan=None,integer=False,code=None,line=None):
            source=d/(name+".cpp");source.write_bytes((fixtures/source.name).read_bytes())
            obj=d/(name+".o");report=d/(name+".jsonl");diag=d/(name+".json")
            q=run(name,[*base,"--strict","-c",source,"-o",obj,"--safety-report="+str(report),
                        "--diagnostic-facts="+str(diag)],negative=code is not None)
            assert report.is_file() and diag.is_file(),(name,q.stderr)
            rows=[json.loads(x) for x in report.read_text().splitlines()]
            policy=next(e for e in rows if e["kind"]=="policy")
            summary=next(e for e in reversed(rows) if e["kind"]=="summary")
            diagnostics=[e for e in rows if e["kind"]=="diagnostic"]
            facts=json.loads(diag.read_text())
            assert policy["scope"]=="native-runtime-scope-v1" and policy["rulesScope"]=="native-language-rules-v1",policy
            assert facts["accepted"]==(code is None) and facts["complete"],facts
            observations[name].update(policy=policy,summary=summary,diagnostics=diagnostics,structured=facts)
            if code:
                assert not obj.exists() and not summary["accepted"] and not summary["validatedObject"],(name,summary)
                hit=[e for e in diagnostics if e.get("code")==code and e.get("line")==line and
                       Path(e.get("file","")).name==source.name and e.get("unsupported")== (code in unknown_codes)]
                assert hit,(name,diagnostics,q.stderr)
                # Same actual rule ID and source point in production schema,
                # not inferred from a stderr substring or failed exit status.
                assert any(e.get("code")==code and e.get("location") and
                           e["location"]["line"]==line and
                           e["location"]["column"]==hit[0]["column"] for e in facts["diagnostics"]),facts
                return
            assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01",name
            assert summary["accepted"] and summary["errors"]==summary["unsafe"]==0 and                    summary["validatedABI"] and summary["validatedMachine"] and summary["validatedObject"],summary
            assert facts["diagnosticCount"]==0,facts
            if loan:
                assert (summary["sharedLoanChecks"],summary["exclusiveLoanChecks"],summary["lexicalLoanEnds"],
                        summary["mutableAliasWrites"])==loan,summary
            if integer:
                assert summary["integerRuleFunctions"]>0 and summary["integerRuleChecks"]>0 and                        summary["integerRuleChecks"]==summary["integerRuleProved"] and                        summary["integerRuleWorkSteps"]>0 and summary["integerRuleStateCells"]>0,summary
            exe=d/name
            run(name+"-link",[*base,"--linker=cxclinker",obj,"-o",exe])
            run(name+"-run",[exe],expected=42)
        for name,loan in (("exclusive-release",(0,1,1,1)),("shared-release",(2,0,2,0)),
                          ("sequential-exclusive",(0,2,2,2))):
            compile_rule(name,loan=loan)
        for name in ("guarded-add","local-divide","unsigned-add","local-shift","local-negate","constant-divisor"):
            compile_rule(name,integer=True)
        for name,code,line in (
            ("exclusive-overlap","CX2001",4),("shared-exclusive","CX2001",4),("shared-mutation","CX2008",4),
            ("exclusive-owner-read","CX2001",4),("exclusive-owner-write","CX2001",4),("uninitialized-owner","CXN0001",3),
            ("raw-pointer","CX1003",2),("literal-div-zero","CX3004",2),("literal-shift","CX3006",2),
            ("literal-overflow","CX3009",2),("local-zero","CX3004",4),("unknown-div","CX3005",2),
            ("unknown-shift","CX3007",2),("unknown-add","CX3008",2),("unknown-negate","CX3008",2),
            ("unknown-rem","CX3005",2),("unknown-rshift","CX3007",2),("unknown-multiply","CX3008",2),
            ("signed-min-div","CX3004",4),("local-invalid-shift","CX3006",4),("local-overflow","CX3009",4)):
            compile_rule(name,code=code,line=line)
    (evidence/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("NATIVE_LANGUAGE_RULES_CLI_PASS cases="+str(len(observations)))
if __name__=="__main__":
    main()
