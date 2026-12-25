# SPDX-License-Identifier: Apache-2.0
"""Actual S02-r2 Hosted C++23 Strict structure/lifetime positive and negatives."""
import argparse,json,subprocess,sys
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path);p.add_argument("--executor",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path);a=p.parse_args()
    d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
    fixtures=Path(__file__).resolve().parent/"strict_statement_structure"
    results={}
    for name,code,marker in [
        ("positive",None,None),("local-escape","CX2004","return local;"),
        ("shared-write","CX2008","value = 2;")
    ]:
        root=d/name;root.mkdir(exist_ok=True)
        src=root/(name+".cpp");src.write_bytes((fixtures/src.name).read_bytes())
        report=root/"safety.jsonl";report.unlink(missing_ok=True)
        exe=root/"subject";exe.unlink(missing_ok=True)
        cmd=[a.compiler.resolve(),"--backend=gcc","-std=c++23","--strict","-fdiagnostics-color=never",
             "-fcx-safety-report="+str(report),src]
        cmd.extend(["-o",exe] if code is None else ["-fsyntax-only"])
        build=subprocess.run(list(map(str,cmd)),capture_output=True,cwd=root,timeout=120)
        (root/"stdout").write_bytes(build.stdout);(root/"stderr").write_bytes(build.stderr)
        events=[json.loads(row) for row in report.read_bytes().splitlines()] if report.exists() else []
        policy=next((e for e in events if e.get("kind")=="policy"),{})
        summary=next((e for e in reversed(events) if e.get("kind")=="summary"),{})
        errors=[e for e in events if e.get("kind")=="diagnostic"]
        run_exit=None
        if code is None:
            ok=build.returncode==0 and policy.get("mode")==1 and summary.get("errors")==0 and summary.get("unsafe")==0 and summary.get("functions",0)>0
            if ok:
                run=subprocess.run([str(a.executor.resolve()),str(exe)],cwd=root,capture_output=True,timeout=30)
                (root/"run.stdout").write_bytes(run.stdout);(root/"run.stderr").write_bytes(run.stderr)
                run_exit=run.returncode;ok=run_exit==0
        else:
            line=next(i for i,s in enumerate(src.read_text().splitlines(),1) if marker in s)
            located=any(e.get("code")==code and Path(e.get("use",{}).get("file","")).name==src.name
                        and e.get("use",{}).get("line")==line for e in errors)
            ok=build.returncode!=0 and policy.get("mode")==1 and located and not exe.exists()
        results[name]={"pass":bool(ok),"compileExit":build.returncode,"runExit":run_exit,"policy":policy,
                       "summary":summary,"actualCodes":[e.get("code") for e in errors]}
        print(name,"PASS" if ok else "FAIL",json.dumps(results[name],sort_keys=True),flush=True)
    (d/"summary.json").write_text(json.dumps(results,indent=2))
    return 0 if all(row["pass"] for row in results.values()) else 1
if __name__=="__main__":sys.exit(main())
