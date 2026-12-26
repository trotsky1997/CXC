#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe affected actual production CLI output after the single coordinated build."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def unique_object(pairs):
    result={}
    for key,value in pairs:
        assert key not in result,key
        result[key]=value
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
        env.pop(key,None)
    actions={};started=time.monotonic_ns()
    def run(label,args,expected):
        trace=out/(label+".trace")
        argv=[str(driver),*map(os.fspath,args)]
        begin=time.monotonic_ns()
        r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                          "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-begin
        (out/(label+".stdout")).write_bytes(r.stdout)
        (out/(label+".stderr")).write_bytes(r.stderr)
        (out/(label+".exit")).write_text(str(r.returncode))
        raw=trace.read_text()
        executed=re.findall(r'execve\("([^"]+)"',raw)
        assert executed==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.stderr,r.stdout)
        actions[label]={"rc":r.returncode,"elapsedNs":elapsed,"stdoutBytes":len(r.stdout),
                        "stderrBytes":len(r.stderr),"actualExecves":executed}
        return r
    def record(r):
        assert r.stderr==b"" and r.stdout.endswith(b"\n"),r
        return json.loads(r.stdout,object_pairs_hook=unique_object)

    version=run("version-text",["--backend=native","--version"],0)
    assert version.stderr==b"" and version.stdout.startswith(b"CXC ") and version.stdout.endswith(b" (CXCfronted, native)\n")
    token='-DOUTPUT_SCOPE=quoted " \\\\ value'
    plan=record(run("plan-json",["--backend=native","--print-plan","--json",token,"-c","unused.cpp"],0))
    assert list(plan)[:5]==["schema","driver","version","upstream","backend"]
    assert plan["schema"]=="cxc.driver.v1" and plan["driver"]=="cxc" and plan["backend"]=="native"
    assert plan["inProcess"] is True and plan["gnuDriver"] is None and token in plan["argv"]
    assert plan["targetSelection"]["status"]=="known" and plan["available"] is True

    inspect=record(run("sdk-json",["sdk","inspect","--root",sdk,"--target","linux-x64","--json",
                                    "--component","freestanding-runtime"],0))
    assert inspect["schema"]=="cxc.native-sdk-discovery.v1" and inspect["accepted"] is True
    assert Path(inspect["root"]).resolve(strict=True)==sdk
    assert inspect["selectedComponents"][0]=="core" and "freestanding-output" in inspect["selectedComponents"]
    assert inspect["components"]["freestanding-output"]["available"] is True
    assert inspect["work"]["outputHeaderFiles"]>0 and inspect["work"]["outputArchiveMembers"]>0

    error=run("error-json",["--backend=invalid-output-scope","--version","--json"],2)
    assert error.stderr==b""
    assert error.stdout==b"""{"schema":"cxc.error.v1","error":"unsupported backend 'invalid-output-scope'"}\n"""
    error_text=run("error-stderr",["--backend=invalid-output-scope","--version"],2)
    assert error_text.stdout==b"" and error_text.stderr==b"cxc: unsupported backend 'invalid-output-scope'\n"

    src=out/"changed-output-report.cpp"
    src.write_text("int main(){return missing_driver_output_name;}\n")
    no_obj=out/"rejected.obj"
    result=run("actual-compile-report",["--backend=native","--target=linux","--compile-device=cpu",
                "-std=c++23","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
                "-ffreestanding","--sdk-component=freestanding-runtime","-O0","--json","-c",src,"-o",no_obj],1)
    report=record(result)
    assert report["schema"]=="cxc.compile.v1" and report["ok"] is False and report["exitCode"]==1
    assert report["backend"]=="native" and report["stdoutBytes"]==0
    assert report["stdout"]=="" and report["stderrEncoding"]=="utf-8"
    assert str(src) in report["stderr"] and "undeclared name" in report["stderr"] and not no_obj.exists()
    assert report["stderrBytes"]==len(report["stderr"].encode("utf-8"))
    observation={"scope":"affected-outer-driver-output-cli","fullNativeStrictSelfBootstrapAccepted":False,
                 "producerRole":"coordinated-maintenance-artifact","actualActions":actions,
                 "planSchema":plan["schema"],"sdkSchema":inspect["schema"],
                 "selectedComponents":inspect["selectedComponents"],"compileStderrBytes":report["stderrBytes"],
                 "elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))

if __name__=="__main__":
    main()
