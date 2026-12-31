#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact diagnostic-only selected static member template assertion context."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--strace",default="strace")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parent
prior=root/"fixtures/native_static_assert_context"
fixture=root/"fixtures/native_member_static_assert_context"
tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"-O0","--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++"]
rows=[]
def save():
    (d/"observation.json").write_text(json.dumps({"scope":"actual-member-template-static-assert-diagnostic-only","actions":rows,"runtimeTemplateAdmission":False,"fullNativeStrictSelfBootstrapAccepted":False},indent=2)+"\n")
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
primary="static assertion failed"
for label,path,line,column,note,rc in [
    ("mismatch",fixture/"mismatch.cpp",7,9,
     "in static member template instantiation: selected::Owner<model::Payload>::copy_at; ownerArgument[0]=model::Payload; functionArgument[0]=model::Wrapper",1),
    ("valid",fixture/"valid.cpp",0,0,None,0),
    ("free-template",fixture/"free-template.cpp",3,5,None,1),
    ("ordinary-member",fixture/"ordinary-member.cpp",4,9,None,1),
    ("prior-class",prior/"class.cpp",5,5,"in class template instantiation: selected::Rejected<model::Payload>",1),
    ("prior-nontemplate",prior/"nontemplate.cpp",2,1,None,1),
]:
    out=d/(label+".obj");facts=d/(label+".diagnostics.json")
    row=run(label,[*base,"--diagnostic-facts="+str(facts),"-c",path,"-o",out],rc,driver)
    report=json.loads(facts.read_text());row["diagnostics"]=report;row["objectExists"]=out.exists();save()
    assert report["accepted"]==(rc==0) and report["complete"] and report["omittedDiagnostics"]==0,report
    if rc==0:
        assert out.read_bytes()[:6]==b"\x7fELF\x02\x01" and not report["diagnostics"],report
        continue
    assert not out.exists(),report
    rows_diag=report["diagnostics"]
    assert len(rows_diag)==(2 if note else 1),report
    error=rows_diag[0]
    assert error["severity"]=="error" and error["stage"]=="semantic" and error["message"]==primary,report
    assert Path(error["location"]["file"]).resolve()==path.resolve() and error["location"]["line"]==line and error["location"]["column"]==column,report
    assert error["range"]["source"]=="written-token" and error["range"]["start"]==error["location"],report
    if note:
        context=rows_diag[1]
        assert context["severity"]=="note" and context["stage"]=="semantic" and context["message"]==note,report
        assert context["location"]==error["location"] and context["range"]==error["range"],report
        assert "NOTE: " in (d/(label+".stderr")).read_text() and note in (d/(label+".stderr")).read_text(),report
    else:assert "NOTE: " not in (d/(label+".stderr")).read_text(),report
print("S40_NATIVE_MEMBER_TEMPLATE_STATIC_ASSERT_DIAGNOSTIC_ACTUAL_PASS",len(rows))
