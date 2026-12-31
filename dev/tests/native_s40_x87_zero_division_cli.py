#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native x87 zero-division values and production source dependency."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;src=dev/"src"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",src]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
def compile(name,source):
    obj=d/(name+".obj");dep=d/(name+".dependencies.json");diag=d/(name+".diagnostics.json")
    run(name,[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",source,"-o",obj])
    fact=json.loads(dep.read_text());assert fact["accepted"] and fact["complete"] and fact["objectBytes"]==obj.stat().st_size
    paths={Path(row["path"]).resolve(strict=True) for row in fact["inputs"]}
    assert (src/"sema/native_x87_zero_division.h").resolve() in paths
    assert not any(x.name in ("limits","native_numeric_limits.hpp") for x in paths),(name,paths)
    assert obj.read_bytes().startswith(b"\x7fELF")
    seen[name]["inputs"]=sorted(map(str,paths));seen[name]["objectBytes"]=obj.stat().st_size;save()
    return obj
obj=compile("actual-x87-specials",dev/"tests/fixtures/native_x87_zero_division/main.cpp")
exe=d/"x87-specials.app";link=d/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
seen["internal-link"]["proof"]=proof;save();run("target",[exe],42)
compile("actual-original-ordinary",src/"sema/constant_floating.cpp")
print("S40 actual Native x87 zero division semantics and original numeric-limits dependency split PASS")
