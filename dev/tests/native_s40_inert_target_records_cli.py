#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual target-model record API separately from inert Strict declaration."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--ordinary-only",action="store_true");p.add_argument("--strict-only",action="store_true")
a=p.parse_args();assert a.ordinary_only!=a.strict_only
root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;src=dev/"src";fixture=dev/"tests/fixtures/native_inert_target_records"
header=(src/"target_model_records.h").resolve()
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",src]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors="replace")
def compile(name,source,strict=False,rc=0):
    obj=d/(name+".obj");dep=d/(name+".dependencies.json");safety=d/(name+".safety.jsonl")
    flags=(["--strict","--safety-report="+str(safety)] if strict else [])
    if rc==0:flags+=["--dependency-facts="+str(dep)]
    run(name,[*base,*flags,"-c",source,"-o",obj],rc)
    if rc==0:
        facts=json.loads(dep.read_text());assert facts["accepted"] and facts["complete"] and facts["objectBytes"]==obj.stat().st_size
        paths={Path(row["path"]).resolve(strict=True) for row in facts["inputs"]}
        assert header in paths
        assert ((src/"target_model.h").resolve() in paths)==(not strict)
        assert obj.read_bytes().startswith(b"\x7fELF")
        seen[name]["inputs"]=sorted(map(str,paths));seen[name]["objectBytes"]=obj.stat().st_size;save()
    if strict:
        rows=[json.loads(x) for x in safety.read_text().splitlines()];seen[name]["report"]=rows;save()
        return obj,next(x for x in rows if x["kind"]=="summary"),rows
    return obj
def link_target(objs):
    exe=d/"target-records.app";link=d/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,*objs,"-o",exe])
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    seen["internal-link"]["proof"]=proof;save();run("target",[exe],42)
if a.ordinary_only:
    provider=compile("ordinary-provider",fixture/"provider.cpp")
    consumer=compile("ordinary-consumer",fixture/"consumer.cpp")
    link_target([provider,consumer])
else:
    obj,s,rows=compile("strict-declarations",fixture/"strict.cpp",True)
    assert s["accepted"] and all(s[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
    for k,v in {"inertRecordDeclarationChecks":3,"inertRecordFieldChecks":17,"inertRecordBytes":17,"inertRecordDemandChecks":0,"objectLayoutChecks":0,"objectLifetimeChecks":0,"objectMemoryRegions":0,"functions":1,"machineFunctions":1}.items():assert s[k]==v,(k,s)
    syms=run("actual-defined-symbols",["nm","-C","--defined-only",obj])
    assert "main" in syms and not any(x in syms for x in ("CxxAbi","DataLayout","OptimizationModel","vtable for","typeinfo for")),syms
    link_target([obj])
    for name,source,message in [
        ("object","#include <target_model_records.h>\nint main(){target_model::CxxAbi r{};return 42;}","object lifetime outside"),
        ("field","#include <target_model_records.h>\nint main(){target_model::DataLayout r{};return r.pointer_bytes;}","object lifetime outside"),
        ("return","#include <target_model_records.h>\ntarget_model::OptimizationModel f(){return {};} int main(){return 42;}","function result/arity outside"),
        ("pointer","struct Bad{unsigned char a;int* p;};int main(){return 42;}","class declaration outside"),
        ("method","struct Bad{unsigned char a;void f();};int main(){return 42;}","class declaration outside"),
        ("bitfield","struct Bad{unsigned char a:4;unsigned char b;};int main(){return 42;}","class declaration outside"),
        ("static","struct Bad{unsigned char a;static int n;};int main(){return 42;}","class declaration outside"),
        ("base","struct Base{int a;};struct Bad:Base{unsigned char b;};int main(){return 42;}","class declaration outside"),
        ("nested","#include <target_model_records.h>\nstruct Bad{target_model::DataLayout nested;unsigned char b;};int main(){return 42;}","class declaration outside")]:
        path=d/(name+".cpp");path.write_text(source+"\n")
        refused,s,rows=compile(name,path,True,1)
        assert not s["accepted"] and not refused.exists()
        assert any(x.get("code")=="CXN0001" and x.get("unsupported") and message in x.get("message","") for x in rows),(name,rows)
print("S40 actual target records",len(seen),"observations PASS", "ordinary" if a.ordinary_only else "strict declaration")
