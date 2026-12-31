#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected actual Native counted string_view front/back const-reference access; no owning range claim."""
import argparse,json,os,re,resource,subprocess,time,shutil
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_view_front_back/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[]
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    header=repo/"sdk/runtime/include/cx/native_string_view.hpp"
    installed=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/native_string_view.hpp"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    if a.installed:assert installed.read_bytes()==header.read_bytes()
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cx/native_string_view.hpp").symlink_to(header);flags+=["-I",overlay]
    def save():(out/"events.json").write_text(json.dumps(events,indent=2)+"\n")
    tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
        env.pop(key,None)
    def run(label,args,status,trace_set="execve,execveat,connect"):
        trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([str(tracer),"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env=env,capture_output=True,timeout=120,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedNs":time.monotonic_ns()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr);save()
        raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and "execveat(" not in raw and "connect(" not in raw
        assert q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    obj=out/"front_back.obj";dep=out/"dependencies.json";diag=out/"diagnostic.json";typed=out/"typed.json"
    run("compile",[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"--typed-facts="+str(typed),"-c",source,"-o",obj],0)
    d=json.loads(dep.read_text());t=json.loads(typed.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    expected=installed if a.installed else header
    core=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/char_traits_core.hpp"
    wrapper=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/string_view"
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and obj.read_bytes()[:4]==b"\x7fELF"
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert {source.resolve(),expected.resolve(),core.resolve(),wrapper.resolve()}<=paths
    assert all(x in {source.resolve(),expected.resolve()} or x.is_relative_to(sdk) for x in paths)
    exe=out/"front_back.app";facts=out/"link.json"
    run("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size
    raw,q=run("target",[exe],42,"execve,execveat,connect,mmap,munmap,brk")
    assert not q.stdout and not q.stderr and not re.search(r"\b(?:mmap|munmap|brk)\(",raw),raw
    if not a.installed:
        for label,args in (("empty-front-runtime",[exe,"front"]),("empty-back-runtime",[exe,"back","empty"])):
            raw,q=run(label,args,-4,"execve,execveat,connect,mmap,munmap,brk")
            assert "SIGILL" in raw and not q.stdout and not q.stderr
            assert not re.search(r"\b(?:mmap|munmap|brk)\(",raw),raw
        for role in ("empty_front","empty_back"):
            neg=out/(role+".obj");negative_diag=out/(role+".diagnostic.json")
            run(role+"-refusal",[*flags,"--diagnostic-facts="+str(negative_diag),"-c",source.parent/(role+".cpp"),"-o",neg],1)
            assert not neg.exists()
            report=json.loads(negative_diag.read_text());assert not report["accepted"] and report["complete"]
            assert any(row["stage"]=="semantic" for row in report["diagnostics"])
        neg=out/"strict.obj";safety=out/"strict.safety.jsonl";strict_diag=out/"strict.diagnostic.json"
        run("strict-refusal",[*flags,"--strict","--safety-report="+str(safety),"--diagnostic-facts="+str(strict_diag),"-c",source,"-o",neg],1)
        assert not neg.exists()
        if safety.exists():assert not json.loads(safety.read_text().splitlines()[-1])["accepted"]
        assert not json.loads(strict_diag.read_text())["accepted"]
    result={"scope":"actual-native-counted-string-view-front-back","installed":a.installed,"actions":events,
            "objectBytes":obj.stat().st_size,"actualInputs":len(paths),"headerBytes":expected.stat().st_size,
            "staticAssertions":source.read_text().count("static_assert("),"link":proof,
            "verifiedActualGuardedTokenByteAccess":True,"verifiedConstReferenceIdentity":True,"verifiedCountedNulHigh":True,"verifiedSameOwnerMutation":True,"emptyRuntimeTraps":0 if a.installed else 2,
            "runtimeAllocationCalls":0}
    (out/"observation.json").write_text(json.dumps(result,indent=2)+"\n");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
