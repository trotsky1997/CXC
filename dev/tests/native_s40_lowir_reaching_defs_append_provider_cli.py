#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual causal reaching-definitions downstream provider after real typed reaching-use append direct gate."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--analyzer",type=Path,required=True)
    p.add_argument("--partition-unit",type=Path,required=True)
    p.add_argument("--original-refusal",type=Path,required=True)
    p.add_argument("--equality-unit",type=Path,required=True)
    p.add_argument("--prior-equality-original",type=Path,required=True)
    p.add_argument("--append-unit",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/lowir_reaching_defs.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/lowir_reaching_defs"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==2899 and src.stat().st_size==2999
    analyzer=json.loads((a.analyzer/"observation.json").read_text())
    imports=(a.analyzer/"production.imports.txt").read_text()
    assert analyzer["status"]=="production-compiled" and analyzer["rc"]==0 and not analyzer["typedProofAccepted"]
    assert (a.analyzer/"production.obj").stat().st_size==analyzer["objectBytes"]==1751472
    assert "U cxc::gpu_compile::reaching_definitions(cxc::gpu_compile::LowirInitFacts const&, unsigned int)" in imports
    current_caller=(repo/"dev/src/gpu_compile/lowir_facts.cpp").read_text()
    assert "for(const auto& partition:facts.init_partitions.partitions)" in current_caller
    assert "auto reached=reaching_definitions(partition,maximum_rounds);" in current_caller
    prior=json.loads((a.partition_unit/"observation.json").read_text())
    assert prior["status"]=="accepted" and [x["rc"] for x in prior["actions"]]==[0,0,0]
    assert prior["actions"][0]["argv"][0]==str(driver) and prior["actions"][0]["retained"]
    v=prior["validatedCases"];res=prior["actualResource"]
    assert v["scalarSlotCounts"]==[130,65] and v["partitionCounts"]==[3,2] and v["firstPartitionFacts"]==[64,64,2]
    assert v["graphNodesPerPartition"]==10 and v["actualCpuSolvedPartitions"]==5 and v["exactPredecessors"]
    assert v["firstDiagnosticSlots"]==[63,129] and v["firstDiagnosticInstructions"]==[4,6]
    assert res["maps"]==res["unmaps"]==461 and res["requestedBytes"]==184938 and res["unreleased"]==0
    assert not prior["strict"] and not prior["gpu"] and len(prior["retainedProviders"])==5
    assert prior["allWeak"]["sharedWeakNames"]==455 and prior["allWeak"]["sharedWeakComparisons"]==925
    assert len(prior["allWeak"]["exactApprovedAliases"])==24 and prior["link"]["accepted"]
    assert prior["link"]["executableBytes"]==283008
    assert any(Path(x).stat().st_size==535640 and "native-slot-init-partitions-count-provider-direct" in x for x in prior["retainedProviders"])
    old=json.loads((a.original_refusal/"observation.json").read_text())
    old_diag=json.loads((a.original_refusal/"production.diagnostics.json").read_text())
    assert old["status"]=="blocked" and old["rc"]==1 and old["currentSourceBytes"]==2899
    assert old["argv"][0]==str(driver) and not old["objectExists"] and not (a.original_refusal/"production.obj").exists()
    assert old_diag["complete"] and not old_diag["accepted"] and old_diag["diagnosticCount"]==1
    cause=old_diag["diagnostics"][0]
    assert cause["message"]=="invalid operands to a comparison" and cause["location"]["file"]==str(src)
    assert cause["location"]["line"]==42 and cause["location"]["column"]==41 and cause["range"]["end"]["column"]==46
    eq=json.loads((a.equality_unit/"observation.json").read_text())
    assert eq["status"]=="accepted" and [v["rc"] for v in eq["actions"]]==[0,0,42]
    assert eq["actions"][0]["argv"][0]==str(driver) and eq["actions"][0]["objectBytes"]==61352
    ev=eq["validatedCases"];er=eq["actualResource"]
    assert ev["queries"]==256 and ev["repetitions"]==32 and ev["nodeIdentities"]==24 and ev["slotStatePreserved"]
    assert ev["emptyMatches"]==ev["earlyMismatches"]==ev["lateMismatches"]==ev["selfMatches"]==32
    assert ev["vectorSizeMismatches"]==ev["permutedMatches"]==64 and ev["boundarySentinel"] and not ev["solverRecomputed"]
    assert er["maps"]==er["unmaps"]==29 and er["requestedBytes"]==3051 and er["unreleased"]==0
    assert er["queryWindowMaps"]==er["queryWindowUnmaps"]==0
    helper=repo/"dev/src/gpu_compile/lowir_reaching_state_equality.hpp"
    assert helper.stat().st_size==682 and "if(reachable[i]!=reaches || !detail::same_reaching_state(before[i],input) || !detail::same_reaching_state(after[i],output))changed=true;" in src.read_text()
    dh=json.loads((a.equality_unit/"consumer.dependencies.json").read_text());st=helper.stat()
    h=[v for v in dh["inputs"] if Path(v["path"]).resolve()==helper.resolve()]
    assert len(h)==1 and (h[0]["device"],h[0]["inode"],h[0]["bytes"])==(st.st_dev,st.st_ino,st.st_size)
    previous=json.loads((a.prior_equality_original/"observation.json").read_text())
    previous_diag=json.loads((a.prior_equality_original/"production.diagnostics.json").read_text())
    assert previous["status"]=="blocked" and previous["rc"]==1 and previous["currentSourceBytes"]==3003
    assert previous["argv"][0]==str(driver) and not previous["objectExists"] and not (a.prior_equality_original/"production.obj").exists()
    assert previous_diag["complete"] and not previous_diag["accepted"] and previous_diag["diagnosticCount"]==1
    cause=previous_diag["diagnostics"][0]
    assert cause["message"]=="no viable function for the call" and cause["location"]["file"]==str(src)
    assert cause["location"]["line"]==55 and cause["location"]["column"]==13 and cause["range"]["end"]["column"]==18
    app=json.loads((a.append_unit/"observation.json").read_text())
    assert app["status"]=="accepted" and [v["rc"] for v in app["actions"]]==[0,0,42]
    assert app["actions"][0]["argv"][0]==str(driver) and app["actions"][0]["objectBytes"]==85944
    av=app["validatedCases"];ar=app["actualResource"]
    assert av["rows"]==4 and av["copiedCounts"]==[0,1,66,66] and av["totalCopied"]==133 and av["sourceNodeIdentities"]==67
    assert av["ascendingUniqueIds"] and av["slotInstructionPreserved"] and av["independentRowOwners"] and av["outerStoragePreserved"] and av["boundarySentinel"] and not av["solverRecomputed"]
    assert ar["maps"]==ar["unmaps"]==71 and ar["requestedBytes"]==6109 and ar["unreleased"]==0
    assert ar["rowLedger"]=={"empty":{"maps":0,"unmaps":0},"single":{"maps":1,"unmaps":0},"large":{"maps":1,"unmaps":0},"repeat":{"maps":1,"unmaps":0}}
    append=repo/"dev/src/gpu_compile/lowir_reaching_use_append.hpp"
    assert append.stat().st_size==832 and "detail::append_reaching_definition_use(result.value.loads,graph.fact_to_slot[slot],graph.node_to_inst[i],definitions);" in src.read_text()
    ad=json.loads((a.append_unit/"consumer.dependencies.json").read_text());ast=append.stat()
    ah=[v for v in ad["inputs"] if Path(v["path"]).resolve()==append.resolve()]
    assert len(ah)==1 and (ah[0]["device"],ah[0]["inode"],ah[0]["bytes"])==(ast.st_dev,ast.st_ino,ast.st_size)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*rows[0]["flags"],"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-causal-lowir-reaching-definitions-append-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "sourceInventoryRow":rows[0],"currentSourceBytes":src.stat().st_size,"analyzerPrior":str(a.analyzer),"priorVerifiedPartitionUnit":str(a.partition_unit),"priorOriginalRefusal":str(a.original_refusal),"directEqualityUnit":str(a.equality_unit),"priorEqualityOriginal":str(a.prior_equality_original),"directAppendUnit":str(a.append_unit),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
        "objectExists":obj.exists(),"strict":False,"gpu":False,"link":False,"target":False,
        "typedExportRequested":False,"typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
        (out/("production"+suffix)).write_bytes(data)
    (out/"observation.json").write_text(json.dumps(result,indent=2))
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[str(driver)] and "execveat(" not in raw and "connect(" not in raw
    diagnostics=json.loads(diag.read_text())
    assert diagnostics["source"]==str(src) and diagnostics["complete"]
    if q.returncode:
        assert not obj.exists() and not diagnostics["accepted"];result["status"]="blocked"
    else:
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert diagnostics["accepted"] and data[:6]==b"\x7fELF\x02\x01"
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        assert any(Path(v["path"]).resolve()==helper.resolve() and (v["device"],v["inode"],v["bytes"])==(st.st_dev,st.st_ino,st.st_size) for v in d["inputs"])
        assert any(Path(v["path"]).resolve()==append.resolve() and (v["device"],v["inode"],v["bytes"])==(ast.st_dev,ast.st_ino,ast.st_size) for v in d["inputs"])
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"production.imports.txt").write_bytes(n.stdout)
        n=subprocess.run(["nm","--defined-only","-C",str(obj)],capture_output=True,check=True);(out/"production.defined.txt").write_bytes(n.stdout)
        assert " T cxc::gpu_compile::reaching_definitions(cxc::gpu_compile::LowirInitFacts const&, unsigned int)" in n.stdout.decode()
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
