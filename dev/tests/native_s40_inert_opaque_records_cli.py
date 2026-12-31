#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact inert opaque type declarations: no object, pointer or call admission."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
driver=root/"bin/cxc";src=Path(__file__).resolve().parent/"fixtures/native_inert_opaque_records/strict.cpp"
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0"]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(key,None)
actions={};started=time.monotonic_ns()
def save():(out/"observations.json").write_text(json.dumps(actions,indent=2)+"\n")
def run(name,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(name+".trace");before=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],
                     cwd=out,env=env,capture_output=True,timeout=120)
    (out/(name+".stdout")).write_bytes(r.stdout);(out/(name+".stderr")).write_bytes(r.stderr)
    (out/(name+".exit")).write_text(str(r.returncode));raw=trace.read_text()
    actions[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-before};save()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    assert r.returncode==rc,(name,r.stderr)
    return r.stdout
def compile(name,source,rc=0):
    obj=out/(name+".obj");safety=out/(name+".safety.jsonl");diagnostics=out/(name+".diagnostics.json")
    flags=["--strict","--safety-report="+str(safety),"--diagnostic-facts="+str(diagnostics)]
    deps=out/(name+".dependencies.json")
    if rc==0:flags+=["--dependency-facts="+str(deps)]
    run(name,[*base,*flags,"-c",source,"-o",obj],rc)
    rows=[json.loads(x) for x in safety.read_text().splitlines()]
    summary=next(x for x in rows if x["kind"]=="summary")
    actions[name]["safety"]=rows;save()
    if rc==0:
        d=json.loads(deps.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        physical=set()
        for x in d["inputs"]:
            path=Path(x["path"]);actual=path.stat()
            assert (actual.st_dev,actual.st_ino,actual.st_size)==(x["device"],x["inode"],x["bytes"])
            physical.add(path.resolve(strict=True))
        stdio=(root/"sysroot/usr/lib/cxc/freestanding-stdio/include/cx/stdio.hpp").resolve(strict=True)
        assert stdio in physical and source.resolve(strict=True) in physical
        actions[name]["physicalInputs"]=sorted(map(str,physical));save()
        assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
    else:
        assert not summary["accepted"] and not obj.exists()
    return obj,summary,rows
obj,s,rows=compile("strict-declarations",src)
assert s["accepted"] and all(s[k] for k in ("validatedLowIR","validatedABI","validatedMachine","validatedObject"))
for k,v in {"sdkInertOpaqueAliasChecks":3,"sdkInertOpaqueForwardChecks":2,"objectLayoutChecks":0,
            "objectLifetimeChecks":0,"objectMemoryRegions":0,"functions":1,"machineFunctions":1,"unsafe":0}.items():
    assert s[k]==v,(k,s)
assert s["sdkInertOpaqueDemandChecks"]>=1 and s["objectBytes"]==obj.stat().st_size
assert any(x.get("coreInertOpaqueScope")=="native-inert-opaque-record-identity-v1" for x in rows)
# Physical object: no opaque storage, typeinfo, vtable or external FILE call.
syms=run("physical-symbols",["/usr/bin/nm","-C",obj],0).decode()
assert re.search(r"\bT main\b",syms) and not re.search(r"\b(U|B|D|C|b|d)\s",syms),syms
assert not any(x in syms for x in ("cx_FILE","Independent","OpaqueOther","owned::Hidden","fclose","fopen","typeinfo","vtable")),syms
image=out/"strict.app";facts=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",image],0)
link=json.loads(facts.read_text())["proof"]
assert link["accepted"] and link["validatedInputs"] and link["validatedImage"] and image.stat().st_size==link["executableBytes"]
actions["internal-link"]["proof"]=link;save();run("target",[image],42)
for name,body,expected in [
    ("local-pointer","#include <cx/stdio.hpp>\nint main(){FILE* p=nullptr;return 42;}","local declaration outside scalar coverage"),
    ("return-pointer","#include <cx/stdio.hpp>\nFILE* f(){return nullptr;} int main(){return 42;}","function result/arity outside native scalar scope"),
    ("external-call","#include <cx/stdio.hpp>\nint main(){return fclose(nullptr);}",""),
    ("pointer-alias","typedef struct Hidden Opaque; using Pointer=Opaque*; int main(){return 42;}","type alias outside the checked native scalar type identity"),
    ("complete-alias","struct Complete {int n;}; typedef Complete Alias;int main(){return 42;}","type alias outside the checked native scalar type identity"),
    ("cross-namespace","namespace own{struct Hidden;} using Alias=own::Hidden;int main(){return 42;}","type alias outside the checked native scalar type identity"),
]:
    path=out/(name+".cpp");path.write_text(body+"\n")
    _,s,rows=compile(name,path,1)
    findings=[x for x in rows if x.get("code")=="CXN0001" and x.get("unsupported") and expected in x.get("message","")]
    assert findings,(name,rows)
    if name=="external-call":
        assert any("call" in x.get("message","") for x in findings),findings
actions["elapsedNs"]=time.monotonic_ns()-started
save();print("S40 actual selected opaque identity and six runtime/identity refusals PASS")
