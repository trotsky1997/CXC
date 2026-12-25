#!/usr/bin/env python3
"""Real CXCfronted Strict immutable local scalar borrow, negative controls and internal link."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--compiler",type=Path,required=True);a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    def check(name, source, success, required):
        src=root/(name+".cpp"); src.write_text(source)
        obj=root/(name+".o");rep=root/(name+".jsonl")
        result=subprocess.run([cxc,"--backend=native","--strict","-std=c++23","-c",src,"-o",obj,"--safety-report="+str(rep)],cwd=root,text=True,capture_output=True,timeout=30)
        rows=[json.loads(x) for x in rep.read_text().splitlines()]
        print(name,result.returncode,rows,result.stderr,flush=True)
        assert (result.returncode==0)==success
        assert rows[0]["scope"]=="native-language-edition-scope-v1" and rows[0]["frontend"]=="CXCfronted"
        assert rows[-1]["accepted"]==success
        if success:
            assert rows[-1]["closedAliasReads"]>=required
            assert obj.read_bytes()[:4]==b"\x7fELF"
            exe=root/name
            subprocess.run([cxc,"--backend=native","--linker=cxclinker",obj,"-o",exe],cwd=root,check=True)
            assert subprocess.run([str(exe)],cwd=root,timeout=5).returncode==42
        else:
            assert not obj.exists()
            assert any(x.get("code")==required for x in rows)
    check("read-only","int main(){ const int owner=42; const int& borrowed=owner; return borrowed; }\n",True,1)
    check("branch-read","int main(){ const int owner=42; const int& borrowed=owner; int answer; if(borrowed==42) answer=borrowed; else answer=0; return answer; }\n",True,2)
    check("mutable","int main(){ int owner=42; int& borrowed=owner; borrowed=1; return owner; }\n",False,"CXN0001")
    check("escape","const int& f(){ const int owner=42; const int& borrowed=owner; return borrowed; }\n",False,"CX2004")
    print("Actual CXCfronted closed readonly scalar aliases and rejected mutation/escape PASS")
