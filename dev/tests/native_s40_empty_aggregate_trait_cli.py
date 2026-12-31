#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual complete zero-member imaginary aggregate excess-arity control."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--strace",default="strace")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parent
fixture=root/"fixtures/native_empty_aggregate_trait"
prior=root/"fixtures/native_parenthesized_scalar_aggregate"
diag_prior=root/"fixtures/native_parenthesized_aggregate_context"
tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-O0"]
rows=[]
def save():
    (d/"observation.json").write_text(json.dumps({"scope":"actual-empty-aggregate-imaginary-arity","actions":rows,"runtimeAggregateAdmission":False,"fullNativeStrictSelfBootstrapAccepted":False},indent=2)+"\n")
def run(label,argv,rc,expected):
    argv=list(map(str,argv));trace=d/(label+".trace");start=time.monotonic_ns()
    result=subprocess.run([str(tracer),"-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv],cwd=d,env=env,capture_output=True,timeout=120)
    elapsed=time.monotonic_ns()-start;raw=trace.read_text()
    (d/(label+".stdout")).write_bytes(result.stdout);(d/(label+".stderr")).write_bytes(result.stderr)
    actual=re.findall(r'execve\("([^"]+)"',raw)
    obs={"label":label,"argv":argv,"rc":result.returncode,"elapsedNs":elapsed,"actualExecs":actual,"traceBytes":trace.stat().st_size}
    rows.append(obs);save()
    assert result.returncode==rc and actual==[str(expected)] and "execveat(" not in raw and "connect(" not in raw,obs
    return obs
obj=d/"tag.obj";diag=d/"tag.diagnostics.json";deps=d/"tag.dependencies.json"
row=run("tag",[*base,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",fixture/"main.cpp","-o",obj],0,driver)
facts=json.loads(diag.read_text());df=json.loads(deps.read_text())
assert facts["accepted"] and facts["complete"] and not facts["diagnostics"] and df["accepted"] and df["complete"] and obj.is_file()
paths=[Path(x["path"]) for x in df["inputs"]]
assert all(x.is_relative_to(sdk/"sysroot") or x==fixture/"main.cpp" for x in paths)
assert all(any(x.name==header for x in paths) for header in ("type_traits","string","initializer_list"))
row["diagnostics"]=facts;row["dependencies"]=df;row["objectBytes"]=obj.stat().st_size;save()
exe=d/"tag.app";link=d/"tag.link.json"
row=run("link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe],0,driver)
proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
row["proof"]=proof;save();run("target",[exe],42,exe)
primary="Native parenthesized aggregate requires 1 to 64 direct aggregate members"
for label,path,tokens in [
    ("bound65",prior/"bound65.cpp",["target=Large;","memberCount=65;","unsupportedShape=over-64-members,"]),
    ("ordinary-empty",diag_prior/"ordinary-empty.cpp",None),
    ("bases-trait",fixture/"bases-trait.cpp",["target=Derived;","memberCount=0;","unsupportedShape=bases,zero-members,"]),
    ("union-trait",fixture/"union-trait.cpp",["target=Choice;","category=union;","unsupportedShape=union,"]),
]:
    out=d/(label+".obj");facts=d/(label+".diagnostics.json")
    row=run(label,[*base,"--diagnostic-facts="+str(facts),"-c",path,"-o",out],1,driver)
    report=json.loads(facts.read_text());row["diagnostics"]=report;row["objectExists"]=out.exists();save()
    assert not out.exists() and report["accepted"] is False and report["complete"] and report["omittedDiagnostics"]==0
    errors=[x for x in report["diagnostics"] if x["severity"]=="error"]
    notes=[x for x in report["diagnostics"] if x["severity"]=="note" and x["message"].startswith("parenthesized aggregate trait context: ")]
    assert len(errors)==1 and errors[0]["message"]==primary and errors[0]["stage"]=="semantic",report
    if tokens is None:assert not notes,report
    else:assert len(notes)==1 and all(t in notes[0]["message"] for t in tokens),report
print("S40_NATIVE_EMPTY_AGGREGATE_TRAIT_ACTUAL_PASS",len(rows))
