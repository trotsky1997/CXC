#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact diagnostic-only imaginary aggregate field context; no new semantics."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--strace",default="strace")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parent
prior=root/"fixtures/native_parenthesized_scalar_aggregate"
fixture=root/"fixtures/native_parenthesized_aggregate_field_context"
tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"-O0"]
rows=[]
def save():
    (d/"observation.json").write_text(json.dumps({"scope":"actual-imaginary-aggregate-field-diagnostic-only","actions":rows,"runtimeAggregateAdmission":False,"fullNativeStrictSelfBootstrapAccepted":False},indent=2)+"\n")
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
primary="Native parenthesized aggregate requires ordinary public nonoverlapping scalar or class fields"
for label,path,tokens in [
    ("volatile",fixture/"volatile.cpp",["target=Device;","memberCount=1; argumentCount=1;","fieldIndex=0;","fieldName=value;","bitField=false; overlapping=false; packed=false;","fieldOffsetBits=","unsupportedField=volatile,","arg[0] requested=int; expression=int; valueCategory=xvalue"]),
    ("reference",fixture/"reference.cpp",["target=Ref;","memberCount=1; argumentCount=1;","fieldIndex=0;","fieldName=value; fieldType=int &; fieldAccess=public;","fieldOffsetBits=0;","unsupportedField=nonfundamental,reference,","arg[0] requested=int &; expression=int; valueCategory=lvalue"]),
    ("bitfield",fixture/"bitfield.cpp",["target=Bits;","memberCount=1; argumentCount=1;","fieldIndex=0;","fieldName=value;","fieldAccess=public; bitField=true; bitWidth=3;","overlapping=false; packed=false;","fieldOffsetBits=0;","unsupportedField=bit-field,"]),
    ("ordinary-volatile",fixture/"ordinary-volatile.cpp",None),
]:
    out=d/(label+".obj");facts=d/(label+".diagnostics.json")
    row=run(label,[*base,"--diagnostic-facts="+str(facts),"-c",path,"-o",out],1,driver)
    report=json.loads(facts.read_text());row["diagnostics"]=report;row["objectExists"]=out.exists();save()
    assert not out.exists() and report["accepted"] is False and report["complete"] and report["omittedDiagnostics"]==0
    errors=[x for x in report["diagnostics"] if x["severity"]=="error"]
    notes=[x for x in report["diagnostics"] if x["severity"]=="note" and x["message"].startswith("parenthesized aggregate trait context: ")]
    assert len(errors)==1 and errors[0]["message"]==primary and errors[0]["stage"]=="semantic",report
    if tokens is None:assert not notes,report
    else:
        assert len(notes)==1 and notes[0]["stage"]=="semantic" and notes[0]["location"]==errors[0]["location"],report
        assert all(t in notes[0]["message"] for t in tokens),report
for label,path in [("nested",prior/"nested.cpp"),("ordinary-nested",fixture/"ordinary-nested.cpp")]:
    out=d/(label+".obj");facts=d/(label+".diagnostics.json")
    row=run(label,[*base,"--diagnostic-facts="+str(facts),"-c",path,"-o",out],0,driver)
    report=json.loads(facts.read_text());row["diagnostics"]=report;row["objectExists"]=out.exists();save()
    assert out.is_file() and report["accepted"] and report["complete"] and not report["diagnosticCount"]
print("S40_NATIVE_AGGREGATE_TRAIT_FIELD_DIAGNOSTIC_ACTUAL_PASS",len(rows))
