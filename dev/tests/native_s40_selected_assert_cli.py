#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native assertion evaluation/diagnostic/fail-stop."""
import argparse,json,os,re,resource,signal,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true")
    p.add_argument("--resume-initial",type=Path,help="retain actual enabled and Strict-disabled controls from initial receipt")
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_selected_assert"
    selected=sdk/"sysroot/usr/lib/cxc/freestanding-output/include"
    wrapper=selected/"cassert" if a.installed else repo/"sdk/native-minimal/freestanding-output/include/cassert"
    header=selected/"cx/native_assert.hpp" if a.installed else repo/"sdk/runtime/include/cx/native_assert.hpp"
    output=selected/"cx/native_output.hpp"
    assert all(f.is_file() for f in (wrapper,header,output))
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
           f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    if not a.installed:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cassert").symlink_to(wrapper);(overlay/"cx/native_assert.hpp").symlink_to(header)
        flags+=["-I",overlay]
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    # Deliberate isolated fail-stop target must not generate a core file.
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    observations=[]
    def step(label,argv,expected):
        started=time.monotonic_ns();trace=out/(label+".trace")
        result=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect,write,writev","-s","8192","-o",str(trace),*map(str,argv)],
                            cwd=out,env=env,capture_output=True,text=True,timeout=120)
        elapsed=time.monotonic_ns()-started
        (out/(label+".stdout")).write_text(result.stdout);(out/(label+".stderr")).write_text(result.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        observations.append({"label":label,"argv":list(map(str,argv)),"rc":result.returncode,"elapsedNs":elapsed,"executed":executed})
        (out/"observations.json").write_text(json.dumps(observations,indent=2))
        assert executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        if expected=="trap":
            assert result.returncode in (-signal.SIGILL,128+signal.SIGILL) and "SIGILL" in raw,(result.returncode,raw,result.stderr)
        else:
            assert result.returncode==expected,(label,result.returncode,result.stderr)
        return result,raw
    labels=("enabled","disabled","failure")
    if a.resume_initial:
        assert not a.installed
        prior=a.resume_initial.resolve(strict=True)
        initial=json.loads((prior/"observations.json").read_text())
        assert [(r["label"],r["rc"]) for r in initial]==[("enabled-compile",0),("enabled-link",0),("enabled-target",42),("disabled-compile",1)]
        assert all(r["argv"][0]==str(driver) and r["executed"]==[str(driver)] for r in initial if r["label"]!="enabled-target")
        summary=json.loads((prior/"disabled.safety.jsonl").read_text().splitlines()[-1])
        assert not summary["accepted"] and summary["errors"]==4 and not summary["validatedObject"] and not (prior/"disabled.o").exists()
        diagnostic=(prior/"disabled-compile.stderr").read_text()
        assert "declaration outside native scalar scope" in diagnostic and diagnostic.count("native scalar scope requires a proved direct scalar operand")==3
        assert (prior/"enabled.o").is_file() and (prior/"enabled.app").is_file()
        assert json.loads((prior/"enabled.dependencies.json").read_text())["accepted"]
        assert json.loads((prior/"enabled.typed.json").read_text())["accepted"]
        assert json.loads((prior/"enabled.link.json").read_text())["proof"]["validatedImage"]
        assert initial[2]["executed"]==[str(prior/"enabled.app")]
        (out/"retained-initial.json").write_text(json.dumps({"receipt":str(prior),"observations":initial},indent=2))
        labels=("disabled","failure")
    for label in labels:
        obj=out/(label+".o");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        compile_flags=list(flags)
        step(label+"-compile",[*compile_flags,f"--dependency-facts={dep}",f"--typed-facts={typed}","-c",fixture/(label+".cpp"),"-o",obj],0)
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native",t
        paths={Path(i["path"]).resolve() for i in d["inputs"]}
        assert wrapper.resolve() in paths
        if label=="disabled":
            assert header.resolve() not in paths and output.resolve() not in paths
        else:
            assert {header.resolve(),output.resolve()}<=paths
        assert obj.read_bytes().startswith(bytes([127])+b"ELF")
        exe=out/(label+".app");link=out/(label+".link.json")
        step(label+"-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
        proof=json.loads(link.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(bytes([127])+b"ELF")
        if label=="disabled":assert proof["sdkOutputMembersSelected"]==0
        if label=="failure":assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
        result,raw=step(label+"-target",[exe],"trap" if label=="failure" else 42)
        if label=="failure":
            src=fixture/"failure.cpp"
            line=next(i for i,s in enumerate(src.read_text().splitlines(),1) if s.strip()=="assert(check_once());")
            expected=f"assertion failed: check_once() at {src}:{line} in fail_case\n"
            assert result.stdout=="assert-check-once\n" and result.stderr==expected,(result.stdout,result.stderr,expected)
        else:
            assert result.stdout==result.stderr=="",(result.stdout,result.stderr)
    if not a.installed:
        if not a.resume_initial:
            obj=out/"strict-disabled.obj";safety=out/"strict-disabled.safety.jsonl"
            result,_=step("strict-disabled",[*flags,"--strict",f"--safety-report={safety}","-c",fixture/"disabled.cpp","-o",obj],1)
            assert not obj.exists()
            summary=json.loads(safety.read_text().splitlines()[-1])
            assert not summary["accepted"] and not summary["validatedObject"]
            assert "declaration outside native scalar scope" in result.stderr and "native scalar scope requires a proved direct scalar operand" in result.stderr
        for label in ("invalid_expression","false_constant"):
            obj=out/(label+".obj");diag=out/(label+".diagnostic.json")
            step(label,[*flags,f"--diagnostic-facts={diag}","-c",fixture/(label+".cpp"),"-o",obj],1)
            assert not obj.exists()
            d=json.loads(diag.read_text());assert not d["accepted"] and d["complete"] and d["diagnostics"]
        obj=out/"strict-enabled.obj";diag=out/"strict-enabled.diagnostic.json";safety=out/"strict-enabled.safety.jsonl"
        step("strict-enabled",[*flags,"--strict",f"--safety-report={safety}",f"--diagnostic-facts={diag}","-c",fixture/"strict_enabled.cpp","-o",obj],1)
        assert not obj.exists()
        d=json.loads(diag.read_text());assert not d["accepted"]
        assert any(row["stage"]=="strict" for row in d["diagnostics"]),d
        if safety.is_file():assert not json.loads(safety.read_text().splitlines()[-1])["accepted"]
    print(f"S40_SELECTED_NATIVE_ASSERT_PASS observations={len(observations)} installed={a.installed}")
if __name__=="__main__":main()
