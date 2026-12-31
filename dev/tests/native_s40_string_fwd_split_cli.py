#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native exception ABI no longer depends on unrelated stream declarations."""
import argparse,json,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",required=True,type=Path);p.add_argument("--directory",required=True,type=Path);p.add_argument("--installed",action="store_true")
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;sdk=dev.parent/"sdk";source_headers=sdk/"runtime/include/cx"
fixture=dev/"tests/fixtures/native_string_fwd_split"
selected=root/"sysroot/usr/lib/cxc";shared=selected/"freestanding-headers/include/cx"
exception=selected/"freestanding-stdexcept/include/cx"
overlay=d/"only-changed-headers/cx"
if a.installed:
    fwd=shared/"native_string_fwd.hpp";ios=shared/"iosfwd_declarations.hpp";abi=exception/"native_stdexcept_abi.hpp"
    includes=[]
else:
    overlay.mkdir(parents=True)
    for name in ("native_string_fwd.hpp","iosfwd_declarations.hpp","native_stdexcept_abi.hpp"):
        shutil.copy2(source_headers/name,overlay/name)
    fwd=overlay/"native_string_fwd.hpp";ios=overlay/"iosfwd_declarations.hpp";abi=overlay/"native_stdexcept_abi.hpp"
    includes=["-I",overlay.parent]
assert all(x.is_file() for x in (fwd,ios,abi))
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=90)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    assert r.returncode==expected,(name,r.returncode,r.stderr)
def compile(name,source,expected_abi,stream):
    obj=d/(name+".obj");dep=d/(name+".dependencies.json")
    run(name,[*base,*includes,"--dependency-facts="+str(dep),"-c",source,"-o",obj])
    facts=json.loads(dep.read_text());assert facts["accepted"] and facts["complete"] and facts["objectBytes"]==obj.stat().st_size
    paths={Path(row["path"]).resolve(strict=True) for row in facts["inputs"]}
    assert fwd.resolve() in paths and expected_abi.resolve() in paths,(name,paths)
    if stream:
        assert ios.resolve() in paths and (selected/"freestanding-string/include/string").resolve() in paths,(name,paths)
    else:
        assert not any(x.name in ("iosfwd","iosfwd_declarations.hpp","string","native_char_string.hpp") for x in paths),(name,paths)
    assert obj.read_bytes().startswith(b"\x7fELF")
    seen[name]["inputs"]=sorted(map(str,paths));seen[name]["objectBytes"]=obj.stat().st_size;save()
    return obj
objs=[]
if not a.installed:
    objs.append(compile("provider",sdk/"runtime/native_stdexcept.cpp",source_headers/"native_stdexcept_abi.hpp",False))
objs.append(compile("abi-only",fixture/"abi_only.cpp",abi,False))
objs.append(compile("iosfwd-thrower",fixture/"iosfwd_thrower.cpp",abi,True))
exe=d/"split.app";link=d/"link.json"
run("link",[*base,"--linker=cxclinker","--link-facts",link,*objs,"-o",exe])
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
assert proof["sdkStdexceptMembersDecoded"]==1 and proof["sdkStdexceptMembersSelected"]==int(a.installed)
seen["link"]["proof"]=proof;save();run("target",[exe],42)
if not a.installed:
    obj=d/"strict.obj";safety=d/"strict.safety.jsonl";diag=d/"strict.diagnostics.json"
    run("strict-abi-only",[*base,*includes,"--strict","--safety-report="+str(safety),"--diagnostic-facts="+str(diag),"-c",fixture/"abi_only.cpp","-o",obj],1)
    assert not obj.exists();rows=[json.loads(x) for x in safety.read_text().splitlines()]
    assert not next(x for x in rows if x["kind"]=="summary")["accepted"]
    findings=[x for x in rows if x.get("code")=="CXN0001"]
    assert any(Path(x["file"]).name=="native_exception_base.hpp" and "class declaration" in x["message"] for x in findings),findings
    assert not any(Path(x["file"]).name=="iosfwd_declarations.hpp" for x in findings),findings
    seen["strict-abi-only"]["report"]=rows;save()
print("S40 actual string-forward dependency split PASS",len(seen),"actions installed",a.installed)
