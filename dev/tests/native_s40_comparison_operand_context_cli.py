#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact diagnostic-only hard C++ comparison operand context."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--strace",default="strace")
p.add_argument("--resume-from",type=Path,help="retain exact first three actual CP101 receipts; execute only missing controls")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
d=a.directory.resolve();d.mkdir(parents=True,exist_ok=False)
root=Path(__file__).resolve().parent
fixture=root/"fixtures/native_comparison_context"
selected_tuple=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/native_tuple.hpp"
tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),"-O0","--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++"]
rows=[]
retained=a.resume_from.resolve(strict=True) if a.resume_from else None
retained_rows={}
if retained:
    assert retained!=d and retained.is_dir()
    original=json.loads((retained/"observation.json").read_text())
    assert original["scope"]=="actual-comparison-operand-diagnostic-only"
    assert [row["label"] for row in original["actions"]]==["tuple","direct","valid"],original
    retained_rows={row["label"]:row for row in original["actions"]}
def save():
    (d/"observation.json").write_text(json.dumps({"scope":"actual-comparison-operand-diagnostic-only","actions":rows,"retainedReceiptDirectory":str(retained) if retained else None,"runtimeComparisonAdmission":False,"fullNativeStrictSelfBootstrapAccepted":False},indent=2)+"\n")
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
primary="invalid operands to a comparison"
for label,path,reported,line,col,end,note,rc in [
    ("tuple",fixture/"tuple.cpp",selected_tuple,146,17,19,True,1),
    ("direct",fixture/"direct.cpp",fixture/"direct.cpp",4,12,12,True,1),
    ("valid",fixture/"valid.cpp",None,0,0,0,False,0),
    ("soft",fixture/"soft.cpp",None,0,0,0,False,0),
    ("nonclass",fixture/"nonclass.cpp",fixture/"nonclass.cpp",2,23,29,False,1),
]:
    location=retained if label in retained_rows else d
    out=location/(label+".obj");facts=location/(label+".diagnostics.json")
    argv=[*base,"--diagnostic-facts="+str(facts),"-c",path,"-o",out]
    if label in retained_rows:
        row=retained_rows[label]
        trace=location/(label+".trace");raw=trace.read_text()
        assert row["argv"]==list(map(str,argv)) and row["rc"]==rc, row
        assert row["actualExecs"]==[str(driver)] and row["traceBytes"]==trace.stat().st_size,row
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(driver)] and "execveat(" not in raw and "connect(" not in raw, row
        report=json.loads(facts.read_text())
        assert row["diagnostics"]==report and row["objectExists"]==out.exists(),row
        row={**row,"retainedReceiptDirectory":str(location)};rows.append(row);save()
    else:
        row=run(label,argv,rc,driver)
        report=json.loads(facts.read_text());row["diagnostics"]=report;row["objectExists"]=out.exists();save()
    assert report["accepted"]==(rc==0) and report["complete"] and report["omittedDiagnostics"]==0,report
    if rc==0:
        assert out.read_bytes()[:6]==bytes((0x7f,0x45,0x4c,0x46,0x02,0x01)) and not report["diagnostics"],report
        continue
    assert not out.exists(),report
    rows_diag=report["diagnostics"]
    assert len(rows_diag)==(2 if note else 1),report
    error=rows_diag[0]
    assert error["severity"]=="error" and error["stage"]=="semantic" and error["message"]==primary,report
    assert Path(error["location"]["file"]).resolve()==reported.resolve() and error["location"]["line"]==line and error["location"]["column"]==col,report
    assert error["range"]["source"]=="written-token" and error["range"]["start"]==error["location"],report
    assert error["range"]["end"]["column"]==end,report
    if note:
        context=rows_diag[1];message=context["message"]
        assert context["severity"]=="note" and context["stage"]=="semantic",report
        assert message.startswith("comparison operand context: leftType="),report
        left,right=message.split("; rightType=")
        assert "model::Left" in left and "const" in left and left.endswith("; leftCategory=lvalue"),report
        assert "model::Right" in right and "const" in right and right.endswith("; rightCategory=lvalue"),report
        assert context["location"]==error["location"] and context["range"]==error["range"],report
        assert "NOTE: " in (location/(label+".stderr")).read_text() and message in (location/(label+".stderr")).read_text(),report
    else:assert "NOTE: " not in (location/(label+".stderr")).read_text(),report
print("S40_NATIVE_COMPARISON_OPERAND_DIAGNOSTIC_ACTUAL_PASS",len(rows))
