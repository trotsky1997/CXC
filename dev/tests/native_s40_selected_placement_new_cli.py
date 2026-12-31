#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected caller storage placement shape; no product/selfhost claim."""
import argparse,collections,json,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    p.add_argument("--overlay",required=True,type=Path)
    p.add_argument("--strace",default="strace")
    a=p.parse_args()
    driver=a.compiler.resolve(strict=True);root=driver.parent.parent
    dev=Path(__file__).resolve().parent.parent;repo=dev.parent
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    overlay=a.overlay.resolve();(overlay/"cx").mkdir(parents=True,exist_ok=False)
    wrapper=repo/"sdk/native-minimal/freestanding-memory/include/new"
    header=repo/"sdk/runtime/include/cx/native_placement_new.hpp"
    (overlay/"new").symlink_to(wrapper)
    (overlay/"cx/native_placement_new.hpp").symlink_to(header)
    source=dev/"tests/fixtures/native_selected_placement_new/main.cpp"
    report={"scope":"native-selected-nonallocating-placement-source",
            "fullBootstrapClaimed":False,"actions":{}}
    def save():(out/"observation.json").write_text(json.dumps(report,indent=2)+"\n")
    def run(label,argv,rc,syscalls="execve,execveat,connect"):
        argv=list(map(str,argv));trace=out/(label+".trace")
        start=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+syscalls,"-s","16384",
                          "-o",str(trace),*argv],cwd=out,capture_output=True,timeout=60)
        elapsed=time.monotonic_ns()-start
        (out/(label+".stdout")).write_bytes(q.stdout)
        (out/(label+".stderr")).write_bytes(q.stderr)
        raw=trace.read_text();execs=re.findall(r'execve\("([^"]+)"',raw)
        report["actions"][label]={"argv":argv,"rc":q.returncode,"elapsedNs":elapsed,
            "actualExecves":execs,"traceBytes":trace.stat().st_size};save()
        assert execs==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
        assert q.returncode==rc,(label,q.returncode,q.stderr)
        return raw
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          "--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime",
          "-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    obj=out/"placement.obj";deps=out/"dependencies.json";typed=out/"typed.json"
    run("ordinary",[*base,"-I",overlay,"--dependency-facts="+str(deps),
        "--typed-facts="+str(typed),"-c",source,"-o",obj],0)
    facts=json.loads(deps.read_text());t=json.loads(typed.read_text())
    paths={Path(row["path"]).resolve(strict=True) for row in facts["inputs"]}
    assert facts["accepted"] and facts["complete"] and facts["objectBytes"]==obj.stat().st_size
    assert t["accepted"] and t["safety"]=="ordinary-native"
    assert {source.resolve(),wrapper.resolve(),header.resolve()}<=paths
    assert all(path in {source.resolve(),wrapper.resolve(),header.resolve()} or
               path.is_relative_to(root/"sysroot") for path in paths)
    report["objectBytes"]=obj.stat().st_size;report["actualInputIdentities"]=len(paths)
    report["actualInputBytes"]=facts["inputBytes"];report["actualProbes"]=facts["probeAttempts"];save()
    exe=out/"placement.app";link=out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size;report["linkProof"]=proof
    raw=run("target",[exe],42,"execve,execveat,connect,mmap,munmap,brk")
    assert not (out/"target.stdout").stat().st_size and not (out/"target.stderr").stat().st_size
    maps=collections.Counter((addr,int(size)) for size,addr in
        re.findall(r'\bmmap\(NULL,\s*(\d+),.*MAP_ANONYMOUS.*\)\s+=\s+(0x[0-9a-f]+)',raw))
    unmaps=collections.Counter((addr,int(size)) for addr,size in
        re.findall(r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',raw))
    # Only the actual known process-lifetime EH arena may be allocated,
    # never placement storage itself. Intentional throws exercise cleanup.
    assert sum(maps.values())==1 and not unmaps and next(iter(maps))[1]==1048576
    assert proof["runtimeEhMembers"]==2
    report["actualProcessLifetimeEhArena"]={"address":next(iter(maps))[0],"bytes":1048576}
    report["placementStorageAllocations"]=0
    report["targetCheckedWork"]={"scalarSuccess":1,"scalarThrow":1,"arraySuccess":2,
        "arrayThrow":1,"successfulArrayElements":6,"failedArrayAttempts":2,
        "exactCallerPointerAndSentinels":True,"actualTargetExit":42}
    save()
    negative=out/"unsupported.obj";diag=out/"unsupported.diagnostics.json"
    run("unsupported",[*base,"-I",overlay,"--diagnostic-facts="+str(diag),"-c",
        source.parent/"unsupported.cpp","-o",negative],1)
    nd=json.loads(diag.read_text());assert not negative.exists() and not nd["accepted"] and nd["complete"]
    assert any(row["stage"]=="semantic" for row in nd["diagnostics"])
    strict=out/"strict.obj";diag=out/"strict.diagnostics.json";safety=out/"strict.safety.jsonl"
    run("strict-refusal",[*base,"-I",overlay,"--strict","--diagnostic-facts="+str(diag),
        "--safety-report="+str(safety),"-c",source,"-o",strict],1)
    d=json.loads(diag.read_text());assert not strict.exists() and not d["accepted"] and d["complete"]
    assert any(row.get("code")=="CXN0001" for row in d["diagnostics"])
    report["unsupportedDiagnostics"]=nd;report["strictDiagnostics"]=d;save()
    print(json.dumps({k:v for k,v in report.items() if k not in ("linkProof","unsupportedDiagnostics","strictDiagnostics")}))

if __name__=="__main__": main()
