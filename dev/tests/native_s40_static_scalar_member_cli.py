#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual static scalar member identities and real selected char integer traits."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();sdk=a.root.resolve(strict=True);driver=sdk/"bin/cxc";out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
fixture=Path(__file__).resolve().parent/"fixtures/native_static_scalar_member"
header=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/char_int_traits_core.hpp"
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0"]
actions={};start=time.monotonic_ns()
def save():(out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
def run(name,argv,rc=0):
    argv=list(map(os.fspath,argv));trace=out/(name+".trace");before=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
                     cwd=out,env=env,capture_output=True,timeout=120)
    (out/(name+".stdout")).write_bytes(r.stdout);(out/(name+".stderr")).write_bytes(r.stderr)
    (out/(name+".exit")).write_text(str(r.returncode));raw=trace.read_text()
    actions[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-before};save()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    assert r.returncode==rc,(name,r.stderr)
    return r.stdout
def compile(name,source,strict=False,rc=0):
    obj=out/(name+".obj");dep=out/(name+".deps.json");safety=out/(name+".safety.jsonl");typed=out/(name+".typed.json")
    flags=(["--strict","--safety-report="+str(safety)] if strict else ["--typed-facts="+str(typed)])
    if rc==0:flags+=["--dependency-facts="+str(dep)]
    run(name,[*base,*flags,"-c",source,"-o",obj],rc)
    if strict:
        rows=[json.loads(s) for s in safety.read_text().splitlines()]
        summary=next(s for s in rows if s["kind"]=="summary");actions[name]["strict"]=rows;save()
        if rc==1:assert not summary["accepted"] and not obj.exists();return obj,summary,rows
    else:
        summary=json.loads(typed.read_text());assert summary["accepted"] and summary["safety"]=="ordinary-native"
    d=json.loads(dep.read_text());assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    physical=set()
    for row in d["inputs"]:
        path=Path(row["path"]);actual=path.stat()
        assert (actual.st_dev,actual.st_ino,actual.st_size)==(row["device"],row["inode"],row["bytes"])
        physical.add(path.resolve(strict=True))
    assert header.resolve(strict=True) in physical and source.resolve(strict=True) in physical
    assert all(x==source.resolve(strict=True) or x.is_relative_to(sdk/"sysroot") for x in physical)
    if strict:assert physical=={source.resolve(strict=True),header.resolve(strict=True)}
    else:assert {"char_traits_core.hpp","native_char_traits.hpp"}<={x.name for x in physical}
    actions[name]["physicalInputs"]=sorted(map(str,physical));actions[name]["objectBytes"]=obj.stat().st_size;save()
    return obj,summary,rows if strict else []
def link_run(name,obj):
    image=out/(name+".app");facts=out/(name+".link.json")
    run(name+"-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",image])
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==image.stat().st_size
    actions[name+"-link"]["proof"]=proof;save();run(name+"-target",[image],42)
obj,s,rows=compile("strict-members",fixture/"strict.cpp",True)
assert s["accepted"] and all(s[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
for k,v in {"staticMemberClassChecks":1,"staticMemberDeclarationChecks":3,"staticMemberBodyChecks":3,
            "staticMemberAbiChecks":3,"staticMemberConstantOnlyChecks":0,"objectMemoryRegions":0,
            "objectLayoutChecks":0,"objectLifetimeChecks":0,"unsafe":0,"functions":4,"machineFunctions":4}.items():
    assert s[k]==v,(k,s)
assert s["staticMemberRuntimeCalls"]==s["staticMemberLowirCalls"] and s["staticMemberLowirCalls"]>=6
assert s["staticMemberDemandChecks"]>=3 and s["staticMemberLowirWork"]>=s["staticMemberLowirCalls"]
assert any(x.get("coreStaticScalarMemberScope")=="native-static-scalar-member-v1" for x in rows)
symbols=run("strict-physical-symbols",["/usr/bin/nm","-C",obj]).decode()
for n in ("eq_int_type","eof","not_eof"):
    assert re.search(r"\b[TtWw]\s+cx::rt::char_int_traits_core::"+n+r"\(",symbols),symbols
assert re.search(r"\bT main\b",symbols) and not re.search(r"\b[BDCbcd]\s+cx::",symbols),symbols
assert "vtable" not in symbols and "typeinfo" not in symbols
relocs=run("strict-physical-relocations",["/usr/bin/readelf","-Wr",obj]).decode()
for n in ("eq_int_type","eof","not_eof"):
    assert any("char_int_traits_core" in line and n in line for line in relocs.splitlines()),(n,relocs)
link_run("strict",obj)
obj,_,_=compile("ordinary-traits",fixture/"ordinary.cpp")
link_run("ordinary",obj)
cases=[
    ("object","#include <cx/char_int_traits_core.hpp>\nint main(){cx::rt::char_int_traits_core x;return x.eof();}"),
    ("pointer-param","struct Bad {static int f(int* x){return 42;}};int main(){return 42;}"),
    ("virtual","struct Bad {virtual int f(){return 42;}};int main(){return 42;}"),
    ("static-address","#include <cx/char_int_traits_core.hpp>\nint main(){auto p=&cx::rt::char_int_traits_core::eq_int_type;return p(1,1)?42:1;}"),
    ("member-pointer","struct Bad {int f(){return 42;}};int main(){auto p=&Bad::f;return 42;}"),
    ("unknown-scope","struct Outer {struct Inner {static int f(){return 42;}};};int main(){return Outer::Inner::f();}"),
    ("full-char-traits","#include <cx/char_traits_core.hpp>\nint main(){return 42;}"),
]
for name,text in cases:
    src=out/(name+".cpp");src.write_text(text+"\n")
    _,s,rows=compile(name,src,True,1)
    assert any(x.get("code")=="CXN0001" and x.get("unsupported") for x in rows),(name,rows)
actions["elapsedNs"]=time.monotonic_ns()-start;save();print("S40 actual static scalar member and selected ordinary integer traits PASS")
