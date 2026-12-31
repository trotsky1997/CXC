#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual original interpreter input-plan declaration vector frontier."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--strace",default="/usr/bin/strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True)
    sdk=driver.parent.parent
    out=a.directory.resolve()
    out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[2]
    source=root/"dev/tests/fixtures/native_vector_first_type/input_plan.cpp"
    obj,diagnostic,deps=out/"input-plan.obj",out/"diagnostics.json",out/"deps.json"
    args=[str(driver),"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++29","--strict","--sysroot="+str(sdk/"sysroot"),"-nostdinc","-nostdinc++",
          "-ffreestanding","--sdk-component=freestanding-runtime","-O0",
          "--diagnostic-facts="+str(diagnostic),"--dependency-facts="+str(deps),
          "-c",str(source),"-o",str(obj)]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH",
                "C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
        env.pop(key,None)
    trace=out/"compiler.trace"
    start=time.monotonic_ns()
    r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(trace),*args],cwd=out,env=env,capture_output=True,timeout=120)
    elapsed=time.monotonic_ns()-start
    (out/"compiler.stdout").write_bytes(r.stdout)
    (out/"compiler.stderr").write_bytes(r.stderr)
    (out/"compiler.exit").write_text(str(r.returncode))
    raw=trace.read_text()
    executed=re.findall(r'execve\("([^"]+)"',raw)
    assert executed==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    assert r.returncode in (0,1),r.stderr
    report=json.loads(diagnostic.read_text())
    assert report["source"]==str(source) and report["complete"]
    assert r.returncode==1 and not report["accepted"] and not obj.exists()
    matched=[x for x in report["diagnostics"] if
            x["stage"]=="semantic" and x["message"]=="static assertion failed" and
            x["location"]["file"].endswith("/cx/native_vector.hpp")]
    assert matched,report
    observation={"scope":"original-input-plan-vector-frontier",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "actualProductionHeader":str(root/"dev/cxc_interpret_input_plan.h"),
                 "actualSource":str(source),"argv":args,"exitCode":r.returncode,"elapsedNs":elapsed,
                 "objectExists":obj.exists(),"actualDiagnostics":report,"matchedVectorDiagnostic":matched,
                 "actualExecves":executed,"linkPerformed":False,"targetExecuted":False}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
