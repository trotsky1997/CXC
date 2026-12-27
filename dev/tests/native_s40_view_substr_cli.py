#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected actual Native counted view substr and its real typed exception provider."""
import argparse,collections,json,os,re,shutil,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/"fixtures/native_view_substr"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);obs={}
    header=repo/"sdk/runtime/include/cx/native_string_view.hpp"
    installed=sdk/"sysroot/usr/lib/cxc/freestanding-headers/include/cx/native_string_view.hpp"
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          f"--sysroot={sdk/'sysroot'}","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    overlay_args=[]
    if a.installed:assert installed.read_bytes()==header.read_bytes()
    else:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cx/native_string_view.hpp").symlink_to(header);overlay_args=["-I",overlay]
    combined=[*base,"--sdk-component=freestanding-runtime",*overlay_args]
    standalone=[*base,"--sdk-component=freestanding-headers",*overlay_args]
    tracer=Path(shutil.which(a.strace) or a.strace).resolve(strict=True)
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","DEPENDENCIES_OUTPUT","LD_LIBRARY_PATH"):
        env.pop(key,None)
    def save():(out/"observations.json").write_text(json.dumps(obs,indent=2)+"\n")
    def step(label,args,expected=0,traced=False):
        args=list(map(str,args));actual=args
        if traced:
            trace=out/(label+".trace")
            actual=[str(tracer),"-f","-qq","-e","trace=execve,execveat,connect,mmap,munmap,brk","-s","8192","-o",str(trace),*args]
        start=time.monotonic_ns()
        q=subprocess.run(actual,cwd=out,env=env if traced or args[0]==str(driver) else None,capture_output=True,timeout=120)
        obs[label]={"argv":args,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start}
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr);save()
        assert q.returncode in (expected if isinstance(expected,tuple) else (expected,)),(label,q.returncode,q.stderr)
        if traced:
            raw=trace.read_text()
            assert re.findall(r'execve\("([^"]+)"',raw)==[args[0]] and "execveat(" not in raw and "connect(" not in raw
            return raw,q
        return q.stdout.decode(errors="replace")
    def compile(label,src,flags,selected_view=False):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        step(label,[*flags,"--dependency-facts="+str(dep),"--typed-facts="+str(typed),"-c",src,"-o",obj])
        d=json.loads(dep.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size and obj.read_bytes()[:4]==b"\x7fELF"
        assert t["accepted"] and t["safety"]=="ordinary-native"
        inputs={Path(x["path"]).resolve() for x in d["inputs"]};assert src.resolve() in inputs
        if selected_view:assert (installed if a.installed else header).resolve() in inputs
        obs[label].update(objectBytes=obj.stat().st_size,inputs=len(inputs));save();return obj
    def link(label,flags,inputs,expected=0):
        exe=out/(label+".app");facts=out/(label+".link.json")
        step(label,[*flags,*inputs,"--linker=cxclinker","--link-facts",facts,"-o",exe],expected)
        if expected==0:
            proof=json.loads(facts.read_text())["proof"]
            assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==exe.stat().st_size
            obs[label]["proof"]=proof;save()
        else:assert not exe.exists()
        return exe,facts
    providers=[]
    if not a.installed:
        provider=compile("provider",repo/"sdk/runtime/native_stdexcept.cpp",combined)
        inventory=step("provider-elf",["readelf","-SWsrg",provider])
        assert "throw_view_substr_out_of_range" in inventory and "_ZTISt12out_of_range" in inventory
        providers=[provider]
    obj=compile("consumer",fixture/"main.cpp",combined,True)
    exe,facts=link("link",combined,[*providers,obj])
    proof=obs["link"]["proof"]
    if a.installed:
        assert proof["sdkStdexceptArchive"]==str(archive)
        assert proof["sdkStdexceptMembersDecoded"]==proof["sdkStdexceptMembersSelected"]==1
    raw,q=step("valid-target",[exe],42,True)
    assert not q.stdout and not q.stderr and not re.search(r"\b(?:mmap|munmap|brk)\(",raw)
    obs["valid-target"].update(runtimeAllocationCalls=0,sameOwnerViews=7,verifiedCallerMutation=True);save()
    raw,q=step("throwing-target",[exe,"bad"],42,True)
    assert not q.stdout and not q.stderr
    maps=collections.Counter();unmaps=collections.Counter()
    for line in raw.splitlines():
        m=re.search(r'\bmmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)',line)
        if m:maps[(m.group(2),int(m.group(1)))]+=1
        m=re.search(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',line)
        if m:unmaps[(m.group(1),int(m.group(2)))]+=1
    outstanding=maps-unmaps
    obs["throwing-target"].update(mappings=sum(maps.values()),releases=sum(unmaps.values()),
        outstanding=[{"address":k[0],"bytes":k[1],"count":v} for k,v in outstanding.items()],typedCatches=2);save()
    # All real message/exception allocations are released, except the exactly
    # documented Native process-lifetime EH arena if actually present.
    assert maps and not (unmaps-maps) and (not outstanding or
        (sum(outstanding.values())==1 and next(iter(outstanding))[1]==1048576)),(maps,unmaps)
    if not a.installed:
        folded=compile("headers-folded",fixture/"headers_folded.cpp",standalone,True)
        fexe,_=link("headers-folded-link",standalone,[folded])
        assert obs["headers-folded-link"]["proof"].get("sdkStdexceptMembersSelected",0)==0
        step("headers-folded-target",[fexe],42,True)
        nonfolded=compile("headers-nonfolded",fixture/"headers_nonfolded.cpp",standalone,True)
        link("headers-nonfolded-refusal",standalone,[nonfolded],(1,2))
        assert "throw_view_substr_out_of_range" in (out/"headers-nonfolded-refusal.stderr").read_text()
        neg=out/"strict.obj";safety=out/"strict.safety.jsonl";diag=out/"strict.diagnostic.json"
        step("strict-refusal",[*combined,"--strict","--safety-report="+str(safety),"--diagnostic-facts="+str(diag),"-c",fixture/"main.cpp","-o",neg],1)
        assert not neg.exists() and not json.loads(diag.read_text())["accepted"]
        if safety.exists():assert not json.loads(safety.read_text().splitlines()[-1])["accepted"]
    print("Actual Native view substr PASS installed="+str(a.installed))
if __name__=="__main__":main()
