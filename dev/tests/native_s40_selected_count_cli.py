#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected count for valid readable representable input ranges."""
import argparse,json,os,re,shutil,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser()
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--installed",action="store_true");p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/"fixtures/native_selected_count"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    installed=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include"
    source_header=repo/"sdk/native-minimal/freestanding-headers/include/algorithm"
    source_primitives=repo/"sdk/runtime/include/cx/algorithm_primitives.hpp"
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
          "-nostdinc","-nostdinc++"]
    core=installed/"cx/iterator_core.hpp"
    vector=sdk/"sysroot/usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp"
    assert core.is_file() and vector.is_file()
    if a.installed:
        header=installed/"algorithm";primitive=installed/"cx/algorithm_primitives.hpp"
        assert header.read_bytes()==source_header.read_bytes() and primitive.read_bytes()==source_primitives.read_bytes()
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True);header=source_header;primitive=source_primitives
        (overlay/"algorithm").symlink_to(header);(overlay/"cx/algorithm_primitives.hpp").symlink_to(primitive)
        base+=["-I",overlay]
    observations={}
    tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
        env.pop(key,None)
    def save():(out/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    def step(label,argv,expected,traced=False):
        argv=list(map(str,argv));actual=argv
        if traced:
            trace=out/(label+".trace")
            actual=[str(tracer),"-f","-qq","-e","trace=execve,execveat,connect,mmap,munmap,brk","-s","8192","-o",str(trace),*argv]
        t=time.monotonic_ns()
        r=subprocess.run(actual,cwd=out,env=env,capture_output=True,timeout=120)
        observations[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t}
        (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr);save()
        assert r.returncode==expected,(label,r.returncode,r.stderr.decode(errors="replace"))
        if traced:
            raw=trace.read_text()
            assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
            assert not r.stdout and not r.stderr
            return raw
    obj=out/"count.obj";dep=out/"count.dependencies.json";typed=out/"count.typed.json"
    step("compile",[*base,"--dependency-facts="+str(dep),"--typed-facts="+str(typed),"-c",fixture/"main.cpp","-o",obj],0)
    d=json.loads(dep.read_text());t=json.loads(typed.read_text())
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and obj.read_bytes()[:4]==b"\x7fELF"
    assert t["accepted"] and t["safety"]=="ordinary-native"
    paths={Path(x["path"]).resolve() for x in d["inputs"]}
    assert {header.resolve(),primitive.resolve(),core.resolve(),vector.resolve()}<=paths
    observations["compile"].update(objectBytes=obj.stat().st_size,inputs=len(d["inputs"]),
        staticAssertions=(fixture/"main.cpp").read_text().count("static_assert("),
        headerBytes=header.stat().st_size,primitiveBytes=primitive.stat().st_size,installed=a.installed);save()
    exe=out/"count";link=out/"count.link.json"
    step("link",[*base,obj,"--linker=cxclinker","--link-facts",link,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==exe.stat().st_size
    observations["link"]["proof"]=proof;save()
    raw=step("byte-and-input-target",[exe],42,True)
    calls={name:len(re.findall(r"\b"+name+r"\(",raw)) for name in ("mmap","munmap","brk")}
    observations["byte-and-input-target"].update(verifiedByteRanges=6,verifiedEqualityCalls=4,
        verifiedIncrements=4,verifiedOrder=1234,allocationSyscalls=calls);save()
    assert all(x==0 for x in calls.values()),calls
    raw=step("owned-arguments-target",[exe,"owned"],42,True)
    active={};maps=unmaps=0
    for line in raw.splitlines():
        m=re.search(r"\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)",line)
        if m:
            size,address=int(m[1]),m[2];assert address not in active;active[address]=size;maps+=1
        m=re.search(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0",line)
        if m:
            address,size=m[1],int(m[2]);assert active.pop(address)==size;unmaps+=1
    observations["owned-arguments-target"].update(verifiedArgumentChecks=5,
        verifiedOwnerUnchanged=True,actualMappings=maps,actualUnmaps=unmaps);save()
    assert maps>0 and maps==unmaps and not active
    if not a.installed:
        for name in ("false","no-equality"):
            obj=out/(name+".obj");diag=out/(name+".diagnostic.json")
            step(name+"-refusal",[*base,"--diagnostic-facts="+str(diag),"-c",fixture/(name+".cpp"),"-o",obj],1)
            assert not obj.exists()
            report=json.loads(diag.read_text());assert not report["accepted"] and report["complete"]
            assert any(row["stage"]=="semantic" for row in report["diagnostics"])
        obj=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
        step("strict-refusal",[*base,"--strict","--safety-report="+str(safety),"--diagnostic-facts="+str(diag),
                              "-c",fixture/"main.cpp","-o",obj],1)
        assert not obj.exists()
        if safety.exists():assert not json.loads(safety.read_text().splitlines()[-1])["accepted"]
        if diag.exists():assert not json.loads(diag.read_text())["accepted"]
    print("Selected actual Native count PASS, installed="+str(a.installed))
if __name__=="__main__":main()
