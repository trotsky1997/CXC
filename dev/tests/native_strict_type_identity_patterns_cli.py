#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected alias-only patterns, scalar use, closed runtime boundary."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent
header=root/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/type_identity_patterns.hpp"
assert header.is_file()
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-headers","-ffreestanding","-O0"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,rc=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==rc,(name,r.returncode,r.stderr)
    return r.stdout.decode(errors="replace")
def compile(name,source,rc=0):
    obj=d/(name+".obj");proof=d/(name+".safety.jsonl");dep=d/(name+".dependencies.json")
    dep_flags=["--dependency-facts="+str(dep)] if rc==0 else []
    run(name,[*base,*dep_flags,"--strict","--safety-report="+str(proof),"-c",source,"-o",obj],rc)
    rows=[json.loads(x) for x in proof.read_text().splitlines()]
    seen[name]["report"]=rows;save()
    return obj,next(x for x in rows if x["kind"]=="summary"),rows,dep
obj,s,rows,dep=compile("actual-type-identities",dev/"tests/fixtures/native_type_identity_patterns/main.cpp")
assert s["accepted"] and all(s[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
for k,v in {"typeOnlyTemplateChecks":10,"typeOnlyTemplateAliasChecks":10,"typeOnlyTemplatePartialChecks":5,"functions":1,"sourceFunctionsChecked":1,"machineFunctions":1,"abiFunctions":1}.items():assert s[k]==v,(k,s)
assert s["objectMemoryRegions"]==0 and s["objectBytes"]==obj.stat().st_size
facts=json.loads(dep.read_text());assert facts["accepted"] and facts["complete"]
paths={Path(row["path"]).resolve(strict=True) for row in facts["inputs"]}
assert header.resolve() in paths
syms=run("actual-defined-symbols",["nm","-C","--defined-only",obj])
assert "main" in syms and not any(x in syms for x in ("type_identity","remove_reference","remove_const","remove_volatile","remove_pointer_impl","vtable for","typeinfo for")),syms
exe=d/"identity.app";link=d/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
seen["internal-link"]["proof"]=proof;save();run("target",[exe],42)
for name,source,message in [
    ("static-data","template<class T> struct Bad {using type=T; static int n;}; int main(){return 42;}","template declaration outside"),
    ("instance-data","template<class T> struct Bad {using type=T; T value;}; int main(){return 42;}","template declaration outside"),
    ("member-body","template<class T> struct Bad {using type=T; int member(){return 1;}}; int main(){return 42;}","template declaration outside"),
    ("virtual-member","template<class T> struct Bad {using type=T; virtual int member();}; int main(){return 42;}","template declaration outside"),
    ("computed-alias","template<class T> struct Bad {using type=T*;}; int main(){return 42;}","template declaration outside"),
    ("double-wrapper","template<class T> struct A {using type=T;}; template<class T> struct A<T**> {using type=T;}; int main(){return 42;}","template declaration outside"),
    ("default","template<class T=int> struct Bad {using type=T;}; int main(){return 42;}","template parameter outside"),
    ("runtime-object","#include <cx/type_identity_patterns.hpp>\nint main(){cx::rt::type_identity<int> object;return 42;}","object lifetime outside")]:
    src=d/(name+".cpp");src.write_text(source+"\n")
    refused,s,rows,_=compile(name,src,1)
    assert not s["accepted"] and not refused.exists()
    assert any(x.get("code")=="CXN0001" and x.get("unsupported") and message in x.get("message","") for x in rows),(name,rows)
print("S40 actual selected type-identity patterns:",len(seen),"observations PASS")
