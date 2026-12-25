#!/usr/bin/env python3
"""Exercise the real Native Strict dispatch, independent report and safe output behavior."""
import argparse,json,os,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True)
a=p.parse_args()
cxc=str(a.compiler.resolve(strict=True))
with tempfile.TemporaryDirectory() as root:
    work=Path(root)
    def run(*args):
        result=subprocess.run([cxc,"--backend=native",*[str(x) for x in args]],
                             cwd=work,capture_output=True,text=True,timeout=80)
        print(result.returncode,*map(str,args),result.stderr,flush=True)
        return result
    def events(path):
        return [json.loads(x) for x in path.read_text().splitlines()]
    good=work/"good.cpp"
    good.write_text("int main(){ int x; x = 42; return x; }\n")
    obj=work/"good.o"; report=work/"good.jsonl"
    assert run("--strict","-c",good,"-o",obj,"--safety-report="+str(report)).returncode==0
    assert obj.read_bytes()[:4]==b"\x7fELF"
    rows=events(report)
    assert rows[0]["frontend"]=="CXCfronted",rows[0]
    plan=run("--strict","-c",good,"--print-plan","--json")
    assert plan.returncode==0 and json.loads(plan.stdout)["frontend"]=="CXCfronted",plan.stdout
    assert rows[-1]["accepted"] and rows[-1]["functions"]==rows[-1]["initializedFunctions"]==1
    assert rows[-1]["initializationPartitions"]==1
    exe=work/"good"
    assert run("--linker=cxclinker",obj,"-o",exe).returncode==0
    assert subprocess.run([str(exe)],timeout=5).returncode==42
    bad=work/"branch.cpp"
    bad.write_text("int f(bool choose){ int x; if(choose) x=42; return x; }\n")
    bad_obj=work/"bad.o"; bad_obj.write_bytes(b"previous")
    bad_report=work/"bad.jsonl"
    assert run("--strict","-c",bad,"-o",bad_obj,"--safety-report="+str(bad_report)).returncode!=0
    assert bad_obj.read_bytes()==b"previous"
    bad_rows=events(bad_report)
    assert not bad_rows[-1]["accepted"]
    assert any(x.get("code")=="CXN1003" and x["line"]==1 and not x["unsupported"] for x in bad_rows)
    spoof=work/"spoof.cpp"
    spoof.write_text('#line 1 "<built-in>"\nint global = 42;\nint main(){ return global; }\n')
    spoof_report=work/"spoof.jsonl"; spoof_obj=work/"spoof.o"
    assert run("--strict","-c",spoof,"-o",spoof_obj,"--safety-report="+str(spoof_report)).returncode!=0
    assert not spoof_obj.exists() and any(x.get("code")=="CXN0001" for x in events(spoof_report))
    header=work/"input.hpp"; header.write_text("using I = int;\n")
    include=work/"include.cpp"; include.write_text('#include "input.hpp"\nI main(){ return 42; }\n')
    before=header.read_bytes()
    assert run("--strict","-c",include,"-o",work/"include.o","--safety-report="+str(header)).returncode!=0
    assert header.read_bytes()==before and not (work/"include.o").exists()
    assert run("--strict","-c",good,"-o",work/"same.o","--safety-report="+str(good)).returncode!=0
    assert good.read_text().startswith("int main")
    for mis in ([ "--strict", "-E", good],["--verified","-c",good],
                ["--strict","--portable","-c",good],["--strict","-c",obj],
                ["--strict","-c",good,"-ftrivial-auto-var-init=zero"],
                ["--strict","-c",good,"--compile-device=gpu"],
                ["--strict",good,"-o",work/"unproved"]):
        assert run(*mis).returncode!=0
    assert not (work/"unproved").exists()
    print("Native-only Strict: actual ELF and internal linker run42, CFG uninit negative, fail-closed modes/output pass")
