#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual driver JSON quote policy and real counted ownership/output."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import time
import tempfile


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--report-work", required=True,type=Path)
    p.add_argument("--strace", default="/usr/bin/strace")
    p.add_argument("--resume-after-compile", action="store_true")
    a = p.parse_args()
    driver = a.compiler.resolve(strict=True)
    sdk = driver.parent.parent
    out = a.directory.resolve()
    if a.resume_after_compile:
        assert out.is_dir() and not (out/"observation.json").exists()
        assert not any((out/(label+".exit")).exists() for label in
                       ("internal-link","actual-target","production-plan","production-compile-report"))
    else:
        out.mkdir(parents=True, exist_ok=False)
    fixture = Path(__file__).resolve().parent / "fixtures/native_driver_quoted_string"
    base = [str(driver), "--backend=native", "--target=linux", "--compile-device=cpu",
            "-std=c++23", "--sysroot=" + str(sdk / "sysroot"), "-nostdinc", "-nostdinc++",
            "-ffreestanding", "--sdk-component=freestanding-runtime", "-O0"]
    env = {**os.environ, "LC_ALL": "C", "NO_COLOR": "1", "PATH": str(driver.parent)}
    for key in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
        env.pop(key, None)
    actions = {}
    started = time.monotonic_ns()

    def run(label, argv, expected, events="execve,execveat,connect"):
        trace = out / (label + ".trace")
        retained=a.resume_after_compile and label=="selected-ordinary"
        if retained:
            r=subprocess.CompletedProcess(argv,int((out/(label+".exit")).read_text()),
                 (out/(label+".stdout")).read_bytes(),(out/(label+".stderr")).read_bytes())
            elapsed=None # first failed observer did not publish action timing
        else:
            begin=time.monotonic_ns()
            r=subprocess.run([a.strace,"-f","-qq","-s","16384","-e","trace="+events,
                              "-o",str(trace),*map(os.fspath,argv)],
                             cwd=out,env=env,capture_output=True,timeout=120)
            elapsed=time.monotonic_ns()-begin
            (out/(label+".stdout")).write_bytes(r.stdout)
            (out/(label+".stderr")).write_bytes(r.stderr)
            (out/(label+".exit")).write_text(str(r.returncode))
        raw = trace.read_text()
        executed = re.findall(r'execve\("([^"]+)"', raw)
        actions[label] = {"rc": r.returncode, "elapsedNs": elapsed, "actualExecves": executed,"retained":retained}
        assert executed == [os.fspath(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode == expected, (label,r.stderr)
        return r,raw

    src,obj=fixture/"main.cpp",out/"witness.obj"
    typed,deps=out/"typed.json",out/"deps.json"
    run("selected-ordinary",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
    t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert d["accepted"] and d["complete"] and d["cacheable"]
    assert {x["path"] for x in d["inputs"]} == set(t["dependencies"]) | {str(src)}
    support=fixture.parents[2]/"src/support"
    headers={(support/x).resolve(strict=True) for x in ("driver_quoted_string.h","utf8_prefix_length.h","quoted_byte_runs.h")}
    physical={Path(x).resolve(strict=True) for x in t["dependencies"]}
    assert headers<=physical,t["dependencies"]
    assert all(x.is_relative_to(sdk/"sysroot") or x in headers for x in physical)
    assert {Path(x["path"]).resolve(strict=True) for x in d["inputs"]}==physical|{src.resolve(strict=True)}
    assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
    app,facts=out/"witness.app",out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkCstdlibMembersDecoded"]==3 and proof["sdkCstdlibMembersSelected"]>=1
    assert app.read_bytes()[:6]==b"\x7fELF\x02\x01" and proof["executableBytes"]==app.stat().st_size
    result,raw=run("actual-target",[app],42,"execve,execveat,connect,mmap,munmap")
    controls=b'"'+b"".join(("\\u%04x"%i).encode() for i in range(32))+b'A\\"\\\\\x7f"'
    valid=bytes.fromhex("c280dfbfe0a080ed9fbfee8080f0908080f48fbfbf")
    malformed=bytes.fromhex("80c0afeda080f490808041c2a2e282")
    replaced=b'"'+b"\\ufffd"*10+b"A\xc2\xa2"+b"\\ufffd"*2+b'"'
    expected=b"\n".join((controls,b'"'+valid+b'"',replaced,b'"'+malformed+b'"'))+b"\n"
    assert result.stdout==expected and result.stderr==b"", (result.stdout,expected)
    active={}
    maps=unmaps=0
    for line in raw.splitlines():
        m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
        if m:
            size,address=int(m[1]),m[2]
            assert address not in active
            active[address]=size
            maps+=1
        m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
        if m:
            address,size=m[1],int(m[2])
            assert active.pop(address)==size
            unmaps+=1
    assert maps==unmaps and maps>0 and not active
    # Actual production driver planner JSON: argv preserves valid UTF-8,
    # sanitizes each invalid high byte, and escapes ASCII control/quotes.
    # No source compilation is requested in this operation.
    token=b'-DPROBE=space "\\\x01\xc2\xa2\xff'
    plan_result,_=run("production-plan",[*base,"--print-plan","--json",token,"-c",src],0)
    plan=json.loads(plan_result.stdout)
    assert plan["schema"]=="cxc.driver.v1",plan
    wanted=token.decode("utf-8","replace")
    assert wanted in plan["argv"],plan["argv"]
    assert b'space \\"\\\\\\u0001\xc2\xa2\\ufffd' in plan_result.stdout,plan_result.stdout
    # Actual affected compile-report JSON on a Linux-native owned task file.
    # Unlike the prior binary/base64 gate, this one uses valid UTF-8 and
    # an ASCII control so the real driver quoted() path is exercised.
    with tempfile.TemporaryDirectory(prefix="driver-quote-",dir=a.report_work.resolve(strict=True)) as temp:
        bad=Path(temp)/'quote-"-tab-\t-\u00a2.cpp'
        bad.write_text("int main(){ return missing_quoted_name; }\n")
        bad_obj=out/"bad-report.obj"
        report_result,_=run("production-compile-report",[*base,"--json","-c",bad,"-o",bad_obj],1)
        report=json.loads(report_result.stdout)
        assert report["schema"]=="cxc.compile.v1" and report["ok"] is False and not bad_obj.exists()
        assert report["stderrEncoding"]=="utf-8",report
        assert str(bad) in report["stderr"] and "undeclared name" in report["stderr"],report
        assert report["stderrBytes"]==len(report["stderr"].encode("utf-8")),report
        assert b"\\u0009" in report_result.stdout,report_result.stdout
        (out/"actual-report-path.txt").write_text(str(bad))
    observation={"scope":"native-driver-quoted-string",
                 "fullNativeStrictSelfBootstrapAccepted":False,
                 "targetValidatedChecks":5,"objectBytes":obj.stat().st_size,
                 "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("inputBytes","inputIdentities","probeAttempts")},
                 "executableBytes":app.stat().st_size,"link":proof,
                 "mallocMappings":maps,"freeMappings":unmaps,"rawOutputHex":result.stdout.hex(),
                 "productionPlanArgument":wanted,"productionReportStderrBytes":report["stderrBytes"],
                 "actualActions":actions,"elapsedNs":time.monotonic_ns()-started}
    (out/"observation.json").write_text(json.dumps(observation,indent=2))
    print(json.dumps(observation))


if __name__=="__main__":
    main()
