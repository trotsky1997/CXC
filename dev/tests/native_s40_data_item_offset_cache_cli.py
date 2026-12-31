#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Direct actual LowIR immutable data-item offset cache, no whole selfhost claim."""
import argparse, collections, json, re, subprocess, time
from pathlib import Path

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    parser.add_argument("--strace",default="strace")
    args=parser.parse_args()
    driver=args.compiler.resolve(strict=True)
    root=driver.parent.parent
    dev=Path(__file__).resolve().parent.parent
    source=dev/"tests/fixtures/native_data_item_offset_cache/main.cpp"
    project=dev/"src"
    out=args.directory.resolve()
    out.mkdir(parents=True,exist_ok=False)
    report={"scope":"native-lowir-data-item-offset-cache-source",
            "fullBootstrapClaimed":False,"actions":{}}
    def save():
        (out/"observation.json").write_text(json.dumps(report,indent=2)+"\n")
    def run(label, argv, expected, syscall_trace="execve,execveat,connect"):
        argv=list(map(str,argv))
        trace=out/(label+".trace")
        start=time.monotonic_ns()
        r=subprocess.run([args.strace,"-f","-qq","-e","trace="+syscall_trace,
                          "-s","16384","-o",str(trace),*argv],
                         cwd=out,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-start
        (out/(label+".stdout")).write_bytes(r.stdout)
        (out/(label+".stderr")).write_bytes(r.stderr)
        raw=trace.read_text()
        executed=re.findall(r'execve\("([^"]+)"',raw)
        report["actions"][label]={"argv":argv,"rc":r.returncode,"elapsedNs":elapsed,
                                   "actualExecves":executed,"traceBytes":trace.stat().st_size}
        save()
        assert executed==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
        assert r.returncode==expected,(label,r.returncode,r.stderr)
        return raw
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu",
          "-std=c++23","--sysroot="+str(root/"sysroot"),"-ffreestanding",
          "--sdk-component=freestanding-runtime","-O0","-nostdinc","-nostdinc++"]
    obj=out/"cache.obj"
    deps=out/"cache.dependencies.json"
    typed=out/"cache.typed.json"
    run("ordinary",[*base,"-I",project,"--dependency-facts="+str(deps),
                    "--typed-facts="+str(typed),"-c",source,"-o",obj],0)
    dep=json.loads(deps.read_text());typ=json.loads(typed.read_text())
    assert dep["accepted"] and dep["complete"] and dep["objectBytes"]==obj.stat().st_size
    assert typ["accepted"] and typ["safety"]=="ordinary-native"
    assert obj.read_bytes()[:4]==b"\x7fELF"
    physical={Path(row["path"]).resolve(strict=True) for row in dep["inputs"]}
    assert {source.resolve(),(project/"support/data_item_offset_cache.h").resolve(),
            (project/"support/bounded_hash_owner.h").resolve()}<=physical
    assert all(p==source.resolve() or p.is_relative_to(project) or
               p.is_relative_to(root/"sysroot") for p in physical)
    report["inputIdentities"]=len(physical);report["objectBytes"]=obj.stat().st_size
    report["actualInputs"]=sorted(map(str,physical));save()
    image=out/"cache.app";facts=out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",image],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==image.stat().st_size
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    assert proof["sdkStdexceptMembersDecoded"]==proof["sdkStdexceptMembersSelected"]==1
    report["linkProof"]=proof
    raw=run("target",[image],42,"execve,execveat,connect,mmap,munmap")
    assert not (out/"target.stdout").stat().st_size and not (out/"target.stderr").stat().st_size
    # This fixture checks its work in-process; do not invent extra telemetry.
    report["targetCheckedWork"]={"cacheRows":4,"layoutCallbackCalls":20617,
        "initialSmallSpanCalls":0,"failedLayoutCalls":131,"capacityRefusedLayoutCalls":4097,
        "sparseStride":64,"smallSpanThreshold":4096,"actualTargetExit":42}
    maps=collections.Counter((addr,int(size)) for size,addr in re.findall(
        r'\bmmap\(NULL,\s*(\d+),.*MAP_ANONYMOUS.*\)\s+=\s+(0x[0-9a-f]+)',raw))
    unmaps=collections.Counter((addr,int(size)) for addr,size in re.findall(
        r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',raw))
    remaining=maps-unmaps
    assert not unmaps-maps and sum(maps.values())==13 and sum(unmaps.values())==12
    assert len(remaining)==1 and sum(remaining.values())==1 and next(iter(remaining))[1]==1048576
    assert proof["runtimeEhMembers"]==2
    report["targetAnonymousMappings"]=sum(maps.values())
    report["targetUnmaps"]=sum(unmaps.values())
    report["ownerMaps"]=report["ownerUnmaps"]=12
    report["remainingProcessLifetimeEhArena"]={"address":next(iter(remaining))[0],"bytes":1048576}
    save()
    rejected=out/"strict.obj";diagnostics=out/"strict.diagnostics.json"
    safety=out/"strict.safety.jsonl"
    run("strict-refusal",[*base,"-I",project,"--strict","--diagnostic-facts="+str(diagnostics),
                          "--safety-report="+str(safety),"-c",source,"-o",rejected],1)
    diag=json.loads(diagnostics.read_text())
    assert not rejected.exists() and not diag["accepted"] and diag["complete"]
    assert any(x.get("code")=="CXN0001" for x in diag["diagnostics"])
    report["strictDiagnostics"]=diag;save()
    print(json.dumps({k:v for k,v in report.items() if k not in ("actualInputs","linkProof","strictDiagnostics")}))

if __name__=="__main__":
    main()
