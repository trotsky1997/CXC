#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build the complete CXC CPU compiler twice in one explicitly recorded stage."""
import argparse
import hashlib
import struct
from concurrent.futures import ThreadPoolExecutor
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

SCHEMA="cxc.native-self-bootstrap.v2"
STAGES={"S40":"ordinary-native","S40strict":"strict"}
MAKE_QUERY='include frontend_source_sets.mk\n.PHONY: s40-native-sources\ns40-native-sources:\n\t@printf "%s\\n" $(CXC_NATIVE_SOURCE_IDS)\n'
MAX_UNITS=4096
MAX_REPORT=32*1024*1024
TIMEOUT=900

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
         ("MAKE","CXC_NATIVE_SOURCE_IDS","MAKEFLAGS","MFLAGS","MAKEOVERRIDES","MAKEFILES","GNUMAKEFLAGS")}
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

def sha256(path):
    digest=hashlib.sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda:stream.read(1024*1024),b""):
            digest.update(chunk)
    return digest.hexdigest()

def elf_file(path, executable=False):
    if not path.is_file() or path.is_symlink():
        return False
    with path.open("rb") as f:
        h=f.read(64)
    if len(h)!=64 or h[:7]!=b"\x7fELF\x02\x01\x01":
        return False
    kind,machine,version=struct.unpack_from("<HHI",h,16)
    if kind!=(2 if executable else 1) or machine!=62 or version!=1:
        return False
    # A header prefix alone cannot witness an object or a linked image.
    offset=struct.unpack_from("<Q",h,32 if executable else 40)[0]
    stride,count=struct.unpack_from("<HH",h,54 if executable else 58)
    return offset>=64 and stride==(56 if executable else 64) and count>0 and offset+count*stride<=path.stat().st_size

def ordinary_object_accepted(action,diagnostic,dependency,object_path):
    if action.get("rc")!=0 or not elf_file(object_path) or not isinstance(diagnostic,dict) or not isinstance(dependency,dict):
        return False
    argv=action.get("argv",[])
    required=("--backend=native","--target=linux","--compile-device=cpu","-std=c++29",
              "-nostdinc","-nostdinc++","-ffreestanding","--sdk-component=freestanding-runtime","-c")
    if any(argv.count(flag)!=1 for flag in required) or any(
            a.startswith(("--strict","--safety-report")) or
            a.startswith("--backend=") and a!="--backend=native" for a in argv):
        return False
    source=action.get("source")
    if (not source or argv[-4:]!=["-c",source,"-o",str(object_path)] or
            action.get("object")!=str(object_path) or
            diagnostic.get("schema")!="cxc.native-diagnostic-facts.v1" or
            diagnostic.get("frontend")!="CXCfronted" or diagnostic.get("omittedDiagnostics")!=0 or
            dependency.get("schema")!="cxc.native-tu-dependencies.v1" or
            dependency.get("safety")!="ordinary-native" or dependency.get("cacheable") is not True or
            dependency.get("cxxEdition")!=29 or dependency.get("object")!=str(object_path) or
            dependency.get("objectBytes")!=object_path.stat().st_size):
        return False
    for facts in (diagnostic,dependency):
        if (facts.get("source")!=source or facts.get("target")!="linux-x64" or
                facts.get("accepted") is not True or facts.get("complete") is not True):
            return False
    inputs=dependency.get("inputs")
    return (isinstance(inputs,list) and all(isinstance(v,dict) for v in inputs) and
            any(v.get("path")==source and v.get("sha256")==action.get("sourceSha256")
                and v.get("sha256")==sha256(source) for v in inputs))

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

def run_generation(root, producer, sysroot, output, source_inventory, state, checkpoint,
                   component="freestanding-runtime", *, stage="S40", jobs=1):
    output.mkdir()
    strict=stage=="S40strict"
    state.update(producer=str(producer),producerSha256=sha256(producer),stage=stage)
    query,raw=invoke([producer,"--backend=native","--version","--json"],root/"dev",output/"version")
    query["accepted"],query["report"]=version_accepted(query,raw,producer)
    state["version"]=query
    checkpoint()
    if not query["accepted"]:
        return {"phase":"version","message":"actual Native CXC producer identity query rejected"}
    base=[str(producer),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++29",f"--sysroot={sysroot}","-nostdinc","-nostdinc++"]
    if component:
        base.extend([f"--sdk-component={component}","-ffreestanding"])
    def compile_unit(item):
        ident=item["id"]
        directory=output/"objects"/ident
        directory.mkdir(parents=True)
        obj=directory/"unit.obj"
        safety=directory/"safety.jsonl"
        diagnostic=directory/"diagnostics.json"
        dependency=directory/"dependencies.json"
        cmd=[*base,"-O0","-fno-strict-aliasing",f"-I{root/'dev/src'}",*item["flags"]]
        if strict:
            cmd.extend(["--strict",f"--safety-report={safety}"])
        cmd.extend([f"--diagnostic-facts={diagnostic}",f"--dependency-facts={dependency}",
                    "-c",item["source"],"-o",str(obj)])
        action,_=invoke(cmd,root/"dev",directory/"compile")
        action.update(id=ident,source=item["source"],sourceSha256=item["sha256"],object=str(obj),
                      diagnosticFacts=str(diagnostic),dependencyFacts=str(dependency),
                      objectBytes=obj.stat().st_size if obj.is_file() and not obj.is_symlink() else 0)
        diag=json_file(diagnostic)
        dep=json_file(dependency)
        if strict:
            rows=json_lines(safety)
            policy=next((x for x in rows if x.get("kind")=="policy"),None)
            summary=next((x for x in rows if x.get("kind")=="summary"),None)
            action.update(safetyReport=str(safety),safetyPolicy=policy,safetySummary=summary)
            action["accepted"]=strict_object_accepted(action,policy,summary,diag,dep,obj)
        else:
            action["accepted"]=ordinary_object_accepted(action,diag,dep,obj)
        if action["accepted"]:
            action.update(objectSha256=sha256(obj),diagnosticSha256=sha256(diagnostic),
                          dependencySha256=sha256(dependency))
        return action

    # Parallel compiles publish in authoritative Make order. Every failure
    # remains visible and prevents the link, even in the last worker.
    objects=[]
    first_error=None
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for action in pool.map(compile_unit,source_inventory):
            state["actions"].append(action)
            state["attempted"]+=1
            state["accepted"]+=int(action["accepted"])
            state["notAttempted"]-=1
            if not action["accepted"] and first_error is None:
                first_error={"phase":"compile","id":action["id"],"source":action["source"],
                             "rc":action["rc"],"message":f"required {stage} production object rejected"}
            if state["attempted"]%32==0:
                checkpoint()
            objects.append(action["object"])
    checkpoint()
    if first_error:
        return first_error
    if sha256(producer)!=state["producerSha256"]:
        return {"phase":"identity","message":"producer changed during compilation"}
    # Verify the complete selected input set before internal linking. Reused
    # headers share one physical read and must agree across all consumers.
    seen={}
    for action in state["actions"]:
        if sha256(action["object"])!=action["objectSha256"] or sha256(action["dependencyFacts"])!=action["dependencySha256"]:
            return {"phase":"identity","id":action["id"],"message":"object or dependency evidence changed"}
        facts=json_file(Path(action["dependencyFacts"]))
        for record in facts.get("inputs",[]):
            path=Path(record["path"]).resolve(strict=True)
            if not (path.is_relative_to(root) or path.is_relative_to(sysroot)):
                return {"phase":"identity","id":action["id"],"message":f"outside source and SDK: {path}"}
            if path not in seen:
                seen[path]=(path.stat().st_size,sha256(path))
            if seen[path]!=(record["bytes"],record["sha256"]):
                return {"phase":"identity","id":action["id"],"message":f"producer input changed: {path}"}
    state["verifiedInputs"]=len(seen)
    binary=output/"cxc"
    facts=output/"link.json"
    link,_=invoke([*base,"--linker=cxclinker","--link-facts",facts,*objects,"-o",binary],
                  root/"dev",output/"link")
    image=json_file(facts)
    proof=image.get("proof") if isinstance(image,dict) else None
    link.update(proof=proof,linkFacts=str(facts),facts=str(facts),output=str(binary),exitCode=link["rc"])
    link["accepted"]=(link["rc"]==0 and elf_file(binary,True) and isinstance(proof,dict) and
                      proof.get("accepted") is True and proof.get("validatedInputs") is True and proof.get("validatedImage") is True and
                      proof.get("linker")=="cxclinker" and proof.get("executableBytes")==binary.stat().st_size)
    state["link"]=link
    checkpoint()
    if not link["accepted"]:
        return {"phase":"link","rc":link["rc"],"message":"actual full native link not accepted"}
    state.update(binary=str(binary),binarySha256=sha256(binary))
    # Discovery binds the selected SDK to its running driver. Use the newly
    # linked compiler to build the entire runtime in a fresh installation,
    # never relabel the preceding generation's compiler or runtime.
    install_root=output/"sdk"
    install,raw=invoke([sys.executable,"-B",root/"sdk/install_native_minimal.py",
        "--compiler",binary,"--root",install_root,"--target","linux-x64",
        "--component","freestanding-runtime","--json"],root,output/"install")
    try:
        report=json.loads(raw)
    except (ValueError,UnicodeError):
        report=None
    installed=install_root/"bin/cxc"
    install["accepted"]=(install["rc"]==0 and isinstance(report,dict) and
        report.get("accepted") is True and report.get("root")==str(install_root) and
        report.get("driver")==str(installed) and elf_file(installed,True) and
        sha256(installed)==state["binarySha256"] and (install_root/"sysroot").is_dir())
    state["install"]=install
    checkpoint()
    if not install["accepted"]:
        return {"phase":"install","rc":install["rc"],"message":"new compiler did not build its SDK"}
    state.update(installedDriver=str(installed),installedSysroot=str(install_root/"sysroot"))
    test,_=invoke([binary,"--version"],root/"dev",output/"execute")
    test["exitCode"]=test["rc"]
    state["test"]=test
    if not test["accepted"]:
        return {"phase":"execute","rc":test["rc"],"message":"linked compiler failed to execute"}
    test,_=invoke([sys.executable,root/"dev/tests/native_s39_cpp2_scalar_cli.py","--compiler",installed,
                   "--sysroot",install_root/"sysroot","--sdk-component","freestanding-runtime",
                   "--directory",output/"product-tests"],root/"dev",output/"product-tests")
    state["productTests"]=test
    checkpoint()
    if not test["accepted"]:
        return {"phase":"product-tests","rc":test["rc"],"message":"built-in Cpp2 regression failed"}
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
    p.add_argument("--stage",choices=STAGES,default="S40")
    p.add_argument("--jobs",type=int,choices=range(1,7),default=1)
    a=p.parse_args()
    if a.sdk_component is None:a.sdk_component="freestanding-runtime"
    if a.stage=="S40" and a.sdk_component!="freestanding-runtime":
        p.error("ordinary production self-bootstrap requires freestanding-runtime")
    root=a.source_root.resolve(strict=True);producer=a.compiler.resolve(strict=True)
    sysroot=a.sysroot.resolve(strict=True);out=a.directory.resolve()
    if out.is_relative_to(root) or out.is_relative_to(sysroot.parent) or out.exists():
        p.error("--directory must be a fresh dedicated output outside source and SDK")
    if not producer.is_file() or not sysroot.is_dir():p.error("real compiler and installed sysroot required")
    out.mkdir(parents=True)
    selected,manifest=inventory(root,out)
    for row in selected:row["sha256"]=sha256(row["source"])
    count=len(selected)
    r={"schema":SCHEMA,"stage":a.stage,"safety":STAGES[a.stage],"jobs":a.jobs,"status":"blocked","sourceRoot":str(root),"seedCompiler":str(producer),
       "seedSysroot":str(sysroot),"sdkComponent":a.sdk_component,"sourceCount":count,"sourceInventory":selected,"manifestQuery":manifest,
       "sourceBytes":sum(x["sourceBytes"] for x in selected),"generation1":blank_generation(count),
       "generation2":blank_generation(count),"blockedAt":None}
    def checkpoint():write_receipt(out,r)
    checkpoint()
    for number,generator in ((1,producer),(2,None)):
        g=r[f"generation{number}"]
        if generator is None:
            parent=r["generation1"]
            generator=Path(parent["installedDriver"])
            sysroot=Path(parent["installedSysroot"])
            if sha256(generator)!=parent["binarySha256"]:
                r["blockedAt"]={"generation":2,"phase":"identity","message":"N1 driver differs from linked product"}
                checkpoint()
                return 1
        blocked=run_generation(root,generator,sysroot,out/f"generation{number}",selected,g,checkpoint,a.sdk_component,stage=a.stage,jobs=a.jobs)
        if blocked:
            r["blockedAt"]={"generation":number,**blocked};checkpoint()
            print(json.dumps({"schema":SCHEMA,"stage":a.stage,"status":"blocked","sourceCount":count,"blockedAt":r["blockedAt"]}))
            return 1
    r["status"]="accepted";checkpoint();print(json.dumps({"schema":SCHEMA,"stage":a.stage,"status":"accepted","sourceCount":count}))
    return 0

if __name__=="__main__":
    raise SystemExit(main())
