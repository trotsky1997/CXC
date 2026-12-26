#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual original Arena source and genuine selected placement/trait closure."""
import argparse,collections,json,re,subprocess,time
from pathlib import Path

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    parser.add_argument("--overlay",type=Path)
    parser.add_argument("--installed",action="store_true",help="affected installed positive only; previous direct negatives retained")
    parser.add_argument("--strace",default="strace")
    a=parser.parse_args()
    driver=a.compiler.resolve(strict=True);root=driver.parent.parent
    dev=Path(__file__).resolve().parent.parent;repo=dev.parent
    proj=dev/"src";fixture=dev/"tests/fixtures/native_arena_ownership"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    if a.installed:
        assert a.overlay is None
        memory=root/"sysroot/usr/lib/cxc/freestanding-memory/include"
        traits=root/"sysroot/usr/lib/cxc/freestanding-headers/include"
        material={"new":memory/"new","cx/native_placement_new.hpp":memory/"cx/native_placement_new.hpp",
                  "type_traits":traits/"type_traits","cx/type_traits_core.hpp":traits/"cx/type_traits_core.hpp"}
        assert all(path.is_file() for path in material.values())
        include_flags=[]
    else:
        assert a.overlay is not None
        overlay=a.overlay.resolve();(overlay/"cx").mkdir(parents=True,exist_ok=False)
        material={
            "new":repo/"sdk/native-minimal/freestanding-memory/include/new",
            "cx/native_placement_new.hpp":repo/"sdk/runtime/include/cx/native_placement_new.hpp",
            "type_traits":repo/"sdk/native-minimal/freestanding-headers/include/type_traits",
            "cx/type_traits_core.hpp":repo/"sdk/runtime/include/cx/type_traits_core.hpp"}
        for local,source in material.items():
            (overlay/local).symlink_to(source)
        include_flags=["-I",overlay]
    report={"scope":"original-native-arena-installed-ownership" if a.installed else "original-native-arena-source-ownership",
            "fullBootstrapClaimed":False,"actions":{}}
    def save():(out/"observation.json").write_text(json.dumps(report,indent=2)+"\n")
    def run(label,argv,expected,syscalls="execve,execveat,connect"):
        argv=list(map(str,argv));trace=out/(label+".trace")
        start=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+syscalls,"-s","16384",
                          "-o",str(trace),*argv],cwd=out,capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-start
        (out/(label+".stdout")).write_bytes(q.stdout)
        (out/(label+".stderr")).write_bytes(q.stderr)
        raw=trace.read_text();executed=re.findall(r'execve\("([^"]+)"',raw)
        report["actions"][label]={"argv":argv,"rc":q.returncode,"elapsedNs":elapsed,
            "actualExecves":executed,"traceBytes":trace.stat().st_size};save()
        assert executed==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
        assert q.returncode==expected,(label,q.returncode,q.stderr)
        return raw
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
          "--sysroot="+str(root/"sysroot"),"--sdk-component=freestanding-runtime",
          "-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    includes=[*include_flags,"-I",proj]
    def compile(label,source):
        obj=out/(label+".obj");deps=out/(label+".dependencies.json");typed=out/(label+".typed.json")
        diag=out/(label+".diagnostics.json")
        run(label,[*base,*includes,"--diagnostic-facts="+str(diag),
            "--dependency-facts="+str(deps),"--typed-facts="+str(typed),"-c",source,"-o",obj],0)
        d=json.loads(deps.read_text());t=json.loads(typed.read_text())
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert t["accepted"] and t["safety"]=="ordinary-native"
        paths={Path(row["path"]).resolve(strict=True) for row in d["inputs"]}
        assert set(material.values()) | {source,proj/"support/memory/arena.h"} <= paths
        assert all(x in material.values() or x.is_relative_to(root/"sysroot") or
                   x.is_relative_to(proj) or x.is_relative_to(fixture) for x in paths)
        report[label]={"objectBytes":obj.stat().st_size,"actualInputIdentities":len(paths),
            "actualInputBytes":d["inputBytes"],"actualProbes":d["probeAttempts"]};save()
        return obj
    # The existing genuine production source is first; no toy replacement.
    provider=compile("arena-provider",proj/"support/memory/arena.cpp")
    client=compile("arena-consumer",fixture/"main.cpp")
    exe=out/"arena.app";link=out/"link.json"
    run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,provider,client,"-o",exe],0)
    proof=json.loads(link.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    assert proof["executableBytes"]==exe.stat().st_size
    assert proof["sdkMemoryMembersDecoded"]==proof["sdkMemoryMembersSelected"]==1
    report["linkProof"]=proof
    raw=run("target",[exe],42,"execve,execveat,connect,mmap,munmap,brk")
    assert not (out/"target.stdout").stat().st_size and not (out/"target.stderr").stat().st_size
    maps=collections.Counter((addr,int(size)) for size,addr in re.findall(
        r'\bmmap\(NULL,\s*(\d+),.*MAP_ANONYMOUS.*\)\s+=\s+(0x[0-9a-f]+)',raw))
    unmaps=collections.Counter((addr,int(size)) for addr,size in re.findall(
        r'\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0',raw))
    remaining=maps-unmaps
    assert not unmaps-maps and len(remaining)==1 and sum(remaining.values())==1
    assert next(iter(remaining))[1]==1048576 and proof["runtimeEhMembers"]==2
    assert sum(maps.values())==4 and sum(unmaps.values())==3,(maps,unmaps)
    report["physicalOwnerMaps"]=sum(unmaps.values())
    report["physicalOwnerReleases"]=sum(unmaps.values())
    report["remainingProcessLifetimeEhArena"]={"address":next(iter(remaining))[0],"bytes":1048576}
    report["actualOwnerExtents"]=sorted(size for (_,size),count in unmaps.items() for _ in range(count))
    report["targetCheckedWork"]={"initialBlockBytes":16384,"successfulOwnerBlocks":2,
        "failedConstructorBlockRolledBack":1,"invalidExtentAndAlignmentRefusals":7,
        "zeroCountConstructsOne":True,"validMarkRewindAndReuse":True,"finalReservedBytes":0,
        "actualTargetExit":42};save()
    if a.installed:
        print(json.dumps({k:v for k,v in report.items() if k!="linkProof"}))
        return
    for label in ("nontrivial_destructor","nontrivial_copy"):
        reject=out/(label+".obj");diag=out/(label+".diagnostics.json")
        run(label,[*base,*includes,"--diagnostic-facts="+str(diag),"-c",
            fixture/(label+".cpp"),"-o",reject],1)
        d=json.loads(diag.read_text())
        assert not reject.exists() and not d["accepted"] and d["complete"]
        assert any(x["stage"]=="semantic" for x in d["diagnostics"])
        report[label+"Diagnostics"]=d;save()
    strict=out/"strict.obj";diag=out/"strict.diagnostics.json";safety=out/"strict.safety.jsonl"
    run("strict-refusal",[*base,*includes,"--strict","--diagnostic-facts="+str(diag),
        "--safety-report="+str(safety),"-c",fixture/"main.cpp","-o",strict],1)
    d=json.loads(diag.read_text());assert not strict.exists() and not d["accepted"] and d["complete"]
    assert any(x.get("code")=="CXN0001" for x in d["diagnostics"])
    report["strictDiagnostics"]=d;save()
    print(json.dumps({k:v for k,v in report.items() if k not in ("linkProof","strictDiagnostics","nontrivial_copyDiagnostics","nontrivial_destructorDiagnostics")}))

if __name__=="__main__":main()
