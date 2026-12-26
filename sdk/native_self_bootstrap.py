#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Attempt the actual complete CXC native CPU compiler twice, Strict only."""
import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

SCHEMA="cxc.native-self-bootstrap.v1"
MAKE_QUERY='include frontend_source_sets.mk\n.PHONY: s40-native-sources\ns40-native-sources:\n\t@printf "%s\\n" $(CXC_NATIVE_SOURCE_IDS)\n'
MAX_UNITS=4096
MAX_REPORT=32*1024*1024
TIMEOUT=300

def json_file(path):
    if not path.is_file() or path.is_symlink() or path.stat().st_size>MAX_REPORT:
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError,UnicodeError,ValueError):
        return None

def json_lines(path):
    if not path.is_file() or path.is_symlink() or path.stat().st_size>MAX_REPORT:
        return []
    try:
        return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines()]
    except (OSError,UnicodeError,ValueError):
        return []

def invoke(argv, cwd, raw, *, stdin=None, env=None, expected=0):
    argv=list(map(str,argv)); raw.parent.mkdir(parents=True,exist_ok=True)
    t=time.monotonic_ns()
    try:
        result=subprocess.run(argv,cwd=cwd,input=stdin,env=env,capture_output=True,timeout=TIMEOUT)
        rc=result.returncode; stdout=result.stdout; stderr=result.stderr; timed_out=False
    except subprocess.TimeoutExpired as ex:
        rc=None; stdout=ex.stdout or b""; stderr=ex.stderr or b""; timed_out=True
    except OSError as ex:
        rc=None; stdout=b""; stderr=str(ex).encode(); timed_out=False
    elapsed=time.monotonic_ns()-t
    out=raw.with_suffix(".stdout");err=raw.with_suffix(".stderr")
    out.write_bytes(stdout);err.write_bytes(stderr)
    return {"argv":argv,"cwd":str(cwd),"rc":rc,"elapsedNs":elapsed,"timedOut":timed_out,
            "stdout":str(out),"stderr":str(err),"accepted":rc==expected},stdout

def inventory(root, output):
    env={k:v for k,v in os.environ.items() if k not in
         ("MAKEFLAGS","MFLAGS","MAKEOVERRIDES","MAKEFILES","GNUMAKEFLAGS")}
    command=["make","--no-print-directory","-f","-","s40-native-sources"]
    rec,data=invoke(command,root/"dev",output/"manifest",stdin=MAKE_QUERY.encode(),env=env)
    if not rec["accepted"]:
        raise ValueError("actual Native Make source inventory failed; see manifest.stderr")
    ids=data.decode("ascii").splitlines()
    return build_inventory(root,ids),rec

def build_inventory(root, ids):
    if not ids or len(ids)+2>MAX_UNITS or len(set(ids))!=len(ids):
        raise ValueError("invalid actual Native CXC source inventory")
    names=[("entry/cxc","dev/cxc.cpp",[]),("entry/cxc_native","dev/cppgm.cpp",["-Dmain=cxc_native_main"])]
    for ident in ids:
        if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_/-]*",ident) or any(x in ("",".","..") for x in ident.split("/")):
            raise ValueError("invalid actual source id: "+ident)
        names.append((ident,"dev/src/"+ident+".cpp",[]))
    if len(set(x[0] for x in names))!=len(names):
        raise ValueError("duplicate actual Native source identity")
    selected=[]
    for ident,rel,flags in names:
        candidate=root/rel
        actual=candidate.resolve(strict=True)
        if not actual.is_relative_to(root) or actual!=candidate or not actual.is_file():
            raise ValueError("not a direct real source in selected source tree: "+rel)
        selected.append({"id":ident,"relative":rel,"source":str(actual),"flags":flags,
                         "sourceBytes":actual.stat().st_size})
    return selected

def blank_generation(count):
    return {"producer":None,"version":None,"actions":[],"attempted":0,"accepted":0,
            "notAttempted":count,"link":None,"binary":None,"test":None}

def elf_file(path, executable=False):
    if not path.is_file() or path.is_symlink():
        return False
    with path.open("rb") as f:
        h=f.read(20)
    return len(h)==20 and h[:6]==b"\x7fELF\x02\x01" and h[18:20]==b"\x3e\x00" and h[16:18]==(b"\x02\x00" if executable else b"\x01\x00")

def strict_object_accepted(action, policy, summary, diagnostic, dependency, object_path):
    return (action["rc"]==0 and elf_file(object_path) and isinstance(policy,dict) and
            policy.get("schema")=="cxc.native.safety.v1" and policy.get("backend")=="native" and
            policy.get("frontend")=="CXCfronted" and policy.get("scope")=="native-runtime-scope-v1" and policy.get("mode")==1 and
            isinstance(summary,dict) and summary.get("accepted") is True and
            all(summary.get(k) is True for k in ("validatedABI","validatedLowIR","validatedMachine","validatedObject")) and
            summary.get("objectBytes")==object_path.stat().st_size and
            isinstance(diagnostic,dict) and diagnostic.get("accepted") is True and diagnostic.get("complete") is True and
            diagnostic.get("schema")=="cxc.native-diagnostic-facts.v1" and diagnostic.get("frontend")=="CXCfronted" and
            diagnostic.get("source")==action["source"] and isinstance(dependency,dict) and
            dependency.get("schema")=="cxc.native-tu-dependencies.v1" and dependency.get("accepted") is True and
            dependency.get("complete") is True and dependency.get("source")==action["source"] and
            dependency.get("object")==action["object"] and dependency.get("objectBytes")==object_path.stat().st_size and
            dependency.get("safety")=="strict")

def version_accepted(rec, stdout, producer):
    try: version=json.loads(stdout)
    except (ValueError,UnicodeError):return False,None
    return (rec["rc"]==0 and version.get("backend")=="native" and version.get("frontend")=="CXCfronted" and
            version.get("inProcess") is True and Path(version.get("executable","")).resolve()==producer),version

def run_generation(root, producer, sysroot, output, source_inventory, state, checkpoint, component=None):
    output.mkdir()
    state["producer"]=str(producer)
    argv=[producer,"--backend=native","--version","--json"]
    query, raw=invoke(argv,root/"dev",output/"version")
    query["accepted"],query["report"]=version_accepted(query,raw,producer)
    state["version"]=query
    checkpoint()
    if not query["accepted"]:
        return {"phase":"version","message":"actual Native CXC producer identity query rejected"}
    base=[producer,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sysroot}"]
    if component in ("freestanding-errno","freestanding-runtime"):base.extend([f"--sdk-component={component}","-ffreestanding"])
    objects=[]
    for item in source_inventory:
        ident=item["id"]
        directory=output/"objects"/ident
        directory.mkdir(parents=True)
        obj=directory/"unit.obj";safety=directory/"safety.jsonl"
        diagnostic=directory/"diagnostics.json";dependency=directory/"dependencies.json"
        cmd=[*base,"--strict","-O0","-fno-strict-aliasing",f"-I{root/'dev/src'}",
             *item["flags"],f"--safety-report={safety}",f"--diagnostic-facts={diagnostic}",
             f"--dependency-facts={dependency}","-c",item["source"],"-o",obj]
        action,_=invoke(cmd,root/"dev",directory/"compile")
        rows=json_lines(safety);policy=next((x for x in rows if x.get("kind")=="policy"),None)
        summary=next((x for x in rows if x.get("kind")=="summary"),None)
        diag=json_file(diagnostic);dep=json_file(dependency)
        action.update(id=ident,source=item["source"],object=str(obj),safetyReport=str(safety),
                      diagnosticFacts=str(diagnostic),dependencyFacts=str(dependency),
                      objectBytes=obj.stat().st_size if obj.is_file() and not obj.is_symlink() else 0,
                      safetyPolicy=policy,safetySummary=summary,diagnostics=diag,dependencies=dep)
        action["accepted"]=strict_object_accepted(action,policy,summary,diag,dep,obj)
        state["actions"].append(action);state["attempted"]+=1
        state["accepted"]+=int(action["accepted"]);state["notAttempted"]-=1
        checkpoint()
        if not action["accepted"]:
            return {"phase":"compile","id":ident,"source":item["source"],"rc":action["rc"],
                    "message":"actual required source did not produce an accepted Native Strict object"}
        objects.append(obj)
    # All actual objects must belong to this new generation; no host objects,
    # archives or previous-generation object substitution is admitted.
    binary=output/"cxc";facts=output/"link.json"
    link,_=invoke([*base,"--linker=cxclinker","--link-facts",facts,*objects,"-o",binary],
                  root/"dev",output/"link")
    image=json_file(facts);proof=image.get("proof") if isinstance(image,dict) else None
    link.update(proof=proof,linkFacts=str(facts),output=str(binary))
    link["accepted"]=(link["rc"]==0 and elf_file(binary,True) and isinstance(proof,dict) and
                      proof.get("accepted") is True and proof.get("validatedInputs") is True and proof.get("validatedImage") is True and
                      proof.get("linker")=="cxclinker" and proof.get("executableBytes")==binary.stat().st_size)
    state["link"]=link
    if link["accepted"]:state["binary"]=str(binary)
    checkpoint()
    if not link["accepted"]:return {"phase":"link","rc":link["rc"],"message":"actual full native link not accepted"}
    return None

def write_receipt(out, receipt):
    p=out/"receipt.tmp"
    p.write_text(json.dumps(receipt,indent=2)+"\n",encoding="utf-8")
    p.replace(out/"receipt.json")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--source-root",type=Path,required=True)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--sysroot",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--sdk-component",choices=["freestanding-errno","freestanding-runtime"])
    a=p.parse_args();root=a.source_root.resolve(strict=True);producer=a.compiler.resolve(strict=True)
    sysroot=a.sysroot.resolve(strict=True);out=a.directory.resolve()
    if out.is_relative_to(root) or out.is_relative_to(sysroot.parent) or out.exists():
        p.error("--directory must be a fresh dedicated output outside source and SDK")
    if not producer.is_file() or not sysroot.is_dir():p.error("real compiler and installed sysroot required")
    out.mkdir(parents=True)
    selected,manifest=inventory(root,out)
    count=len(selected)
    r={"schema":SCHEMA,"status":"blocked","sourceRoot":str(root),"seedCompiler":str(producer),
       "seedSysroot":str(sysroot),"sdkComponent":a.sdk_component,"sourceCount":count,"sourceInventory":selected,"manifestQuery":manifest,
       "sourceBytes":sum(x["sourceBytes"] for x in selected),"generation1":blank_generation(count),
       "generation2":blank_generation(count),"blockedAt":None}
    def checkpoint():write_receipt(out,r)
    checkpoint()
    for number,generator in ((1,producer),(2,None)):
        g=r[f"generation{number}"]
        if generator is None:generator=Path(r["generation1"]["binary"])
        blocked=run_generation(root,generator,sysroot,out/f"generation{number}",selected,g,checkpoint,a.sdk_component)
        if blocked:
            r["blockedAt"]={"generation":number,**blocked};checkpoint()
            print(json.dumps({"schema":SCHEMA,"status":"blocked","sourceCount":count,"blockedAt":r["blockedAt"]}))
            return 1
    # Run the actual previously established Native Cpp2 compiler regression
    # with the second-generation executable, not the seed. This test cannot
    # stand in for the full production source build above.
    g=r["generation2"];binary=Path(g["binary"])
    test,_=invoke([sys.executable,root/"dev/tests/native_s39_cpp2_scalar_cli.py","--compiler",binary,
                   "--sysroot",sysroot,"--directory",out/"generation2/product-tests"],root/"dev",out/"generation2/product-tests")
    g["test"]=test
    if not test["accepted"]:
        r["blockedAt"]={"generation":2,"phase":"product-tests","rc":test["rc"],"message":"actual second-generation product test did not pass"}
        checkpoint();return 1
    r["status"]="accepted";checkpoint();print(json.dumps({"schema":SCHEMA,"status":"accepted","sourceCount":count}))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
