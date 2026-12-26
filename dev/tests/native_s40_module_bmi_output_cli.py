#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual scoped Native BMI JSON sink; codec and acceptance remain separate."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
from types import SimpleNamespace

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True);p.add_argument("--strace",default="strace")
    p.add_argument("--replay",type=Path,help="verify retained exact raw actions without rerun")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_module_bmi_output/main.cpp"
    report_dir=a.directory.resolve();report_dir.mkdir(parents=True,exist_ok=False)
    out=a.replay.resolve(strict=True) if a.replay else report_dir
    prior=json.loads((out/"observations.json").read_text()) if a.replay else None
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}","-O0","-ffreestanding","--sdk-component=freestanding-runtime"]
    observations=[];env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def step(label,argv,expected):
        trace=out/(label+".trace")
        if prior is not None:
            row=prior[len(observations)]
            assert row["label"]==label and row["argv"]==list(map(str,argv)) and row["rc"]==expected
            r=SimpleNamespace(returncode=row["rc"],stdout=(out/(label+".stdout")).read_bytes(),stderr=(out/(label+".stderr")).read_bytes())
            raw=trace.read_text()
        else:
            start=time.monotonic_ns()
            r=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect,mmap,munmap,openat,write,close","-s","8192","-o",str(trace),*map(str,argv)],cwd=out,env=env,capture_output=True,timeout=180)
            elapsed=time.monotonic_ns()-start
            (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
            raw=trace.read_text()
            row={"label":label,"argv":list(map(str,argv)),"rc":r.returncode,"elapsedNs":elapsed,"executed":re.findall(r'execve\("([^"]+)"',raw)}
        executed=re.findall(r'execve\("([^"]+)"',raw)
        assert row["executed"]==executed==[str(argv[0])] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.returncode,r.stderr)
        observations.append(row)
        (report_dir/"observations.json").write_text(json.dumps(observations,indent=2))
        return r,raw
    obj=out/"bmi-output.obj";deps=out/"dependencies.json";typed=out/"typed.json"
    step("ordinary-compile",[*flags,f"--dependency-facts={deps}",f"--typed-facts={typed}","-c",source,"-o",obj],0)
    d=json.loads(deps.read_text());t=json.loads(typed.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
    required={source,repo/"dev/src/driver/native_module_bmi.h",repo/"dev/src/driver/native_module_bmi_json.h",repo/"dev/src/support/byte_output.h",repo/"dev/src/support/quoted_byte_runs.h"}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert t["accepted"] and t["safety"]=="ordinary-native" and required<=paths
    assert all(path in required or path.is_relative_to(sdk) for path in paths),paths
    assert obj.read_bytes().startswith(b"\x7fELF")
    exe=out/"bmi-output.app";link=out/"link.json"
    step("internal-link",[*flags,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
    assert proof["executableBytes"]==exe.stat().st_size and exe.read_bytes().startswith(b"\x7fELF")
    untouched=out/"read-only.bin"
    if not a.replay:untouched.write_bytes(b"task-owned-input")
    result,trace=step("target",[exe],42)
    escaped_file=b'x\\"\\\\'+bytes((0xc3,0xa9,0x80,0x7f))
    exports=b'[{"name":"selected","symbol":"selected","returnType":"u32","parameterTypes":["i32","bool"],"file":"'+escaped_file+b'","line":4294967295,"column":7,"linkage":"C","attachment":"global-module","noexcept":true}]'
    common=b'","scope":"native-module-provider-v1","accepted":true,"validatedBmi":true,"module":"sample","target":"linux-x64","cxxEdition":23,"typedDeclarations":2,"privateFunctions":1,"exportedFunctions":1,"bmiBytes":134,"bmiReadRecords":1'
    prefix=b'{"schema":"cxc.native-module-'
    inspect=prefix+b'bmi.v1'+common+b',"exportRecords":'+exports+b'}\n'
    source_quoted=b'a\\u0000\\u000a\\u000d\\u0009\\u0001\\u001f\\"\\\\'+bytes((0xff,))
    provider=prefix+b'provider.v1'+common+b',"source":"'+source_quoted+b'","object":"o.obj","bmi":"m.bmi","objectBytes":18446744073709551615,"bmiWriteRecords":1,"validatedObject":true,"exportRecords":'+exports+b'}\n'
    expected=inspect+provider+exports+b'\n[]\n'
    assert result.stdout==expected and result.stderr==b"",(result.stdout,expected,result.stderr)
    assert untouched.read_bytes()==b"task-owned-input"
    lines=trace.splitlines()
    opens=[(i,re.search(r'openat\(AT_FDCWD, "read-only\.bin", O_RDONLY[^)]*\)\s+= (\d+)$',line)) for i,line in enumerate(lines)]
    opens=[(i,m) for i,m in opens if m]
    assert len(opens)==1
    i,m=opens[0];fd=m[1]
    closes=[j for j in range(i+1,len(lines)) if re.search(rf'\bclose\({fd}\)\s+= 0$',lines[j])]
    assert len(closes)==1 and not any(re.search(rf'\bwrite\({fd},',line) for line in lines[i+1:closes[0]])
    # Target42 checks first and subsequent writer calls fail, sticky io_error,
    # and successful fclose. Actual pre-write mode check produces no EBADF syscall.
    if prior is not None:assert len(prior)==len(observations)
    (report_dir/"actual-output.json").write_text(json.dumps({"stdoutBytes":len(result.stdout),"stderrBytes":len(result.stderr),"inputUnchanged":True,"expectedExactBytes":True,"readOnlyOpenFd":int(fd),"readOnlyClose":True,"readOnlyWriteAttempts":0,"stickyFailureVerifiedByTarget":True,"replayed":bool(a.replay),"retainedReceipt":str(out)},indent=2))
    print(f"S40_NATIVE_MODULE_BMI_OUTPUT_PASS actions={len(observations)} stdoutBytes={len(result.stdout)}")
if __name__=="__main__":main()
