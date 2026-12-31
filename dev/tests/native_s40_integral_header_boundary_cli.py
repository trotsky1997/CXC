#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual isolated integral-header boundary and original-source dependency check."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
a=p.parse_args();root=a.root.resolve(strict=True);d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
dev=Path(__file__).resolve().parent.parent;src=dev/"src"
base=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",src]
seen={}
def save(): (d/"observations.json").write_text(json.dumps(seen,indent=2)+"\n")
def run(name,args,expected=0):
    argv=list(map(str,args));start=time.monotonic_ns();r=subprocess.run(argv,cwd=d,capture_output=True,timeout=120)
    seen[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-start}
    (d/(name+".stdout")).write_bytes(r.stdout);(d/(name+".stderr")).write_bytes(r.stderr);save()
    if expected is not None: assert r.returncode==expected,(name,r.returncode,r.stderr)
    return r.returncode
def compile(name,source,expected=0):
    obj=d/(name+".obj");dep=d/(name+".dependencies.json");diag=d/(name+".diagnostics.json")
    rc=run(name,[*base,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",source,"-o",obj],expected)
    if rc!=0:
        assert not obj.exists()
        return None
    facts=json.loads(dep.read_text())
    assert facts["accepted"] and facts["complete"] and facts["objectBytes"]==obj.stat().st_size
    paths={Path(row["path"]).resolve(strict=True) for row in facts["inputs"]}
    assert (src/"sema/integral_arithmetic.h").resolve() in paths and (src/"sema/semantic_types.h").resolve() in paths
    excluded={"semantic_graph.h","stdexcept","native_stdexcept.hpp","native_stdexcept_abi.hpp","native_exception_base.hpp","iosfwd","iosfwd_declarations.hpp","type_traits_core.hpp","utility_core.hpp","owned_char_storage.hpp"}
    assert not any(x.name in excluded for x in paths),(name,paths)
    assert obj.read_bytes().startswith(b"\x7fELF")
    seen[name]["inputs"]=sorted(map(str,paths));seen[name]["objectBytes"]=obj.stat().st_size;save()
    return obj
obj=compile("actual-interface",dev/"tests/fixtures/native_integral_header_boundary/main.cpp")
exe=d/"interface.app";link=d/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe])
proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
seen["internal-link"]["proof"]=proof;save();run("target",[exe],42)
# This is the actual original product TU (not a copied representative).
# One ordinary compile is used to verify the real physical dependency closure,
# not to establish Strict source safety; failure is a recorded blocker.
original=compile("actual-original-ordinary",src/"sema/constant_floating.cpp",None)
if original is None:
    print("S40 original ordinary source remains blocked; actual raw retained")
    raise SystemExit(2)
print("S40 actual integral header boundary and original ordinary compile PASS")
