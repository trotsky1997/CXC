#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual causal current slot initialization partitions caller after true TLS use counting."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--inventory",type=Path,required=True)
    p.add_argument("--analyzer",type=Path,required=True)
    p.add_argument("--init-unit",type=Path,required=True)
    p.add_argument("--original",type=Path,required=True)
    p.add_argument("--lookup-unit",type=Path,required=True)
    p.add_argument("--prior-lookup-original",type=Path,required=True)
    p.add_argument("--append-unit",type=Path,required=True)
    p.add_argument("--prior-append-original",type=Path,required=True)
    p.add_argument("--tls-unit",type=Path,required=True)
    p.add_argument("--prior-tls-original",type=Path,required=True)
    p.add_argument("--partition-unit",type=Path,required=True)
    p.add_argument("--prior-empty-original",type=Path,required=True)
    p.add_argument("--order-unit",type=Path,required=True)
    p.add_argument("--prior-order-original",type=Path,required=True)
    p.add_argument("--count-unit",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    src=repo/"dev/src/gpu_compile/lowir_slot_init_partitions.cpp"
    inv=json.loads(a.inventory.read_text())
    rows=[v for v in inv["sourceInventory"] if v["id"]=="gpu_compile/lowir_slot_init_partitions"]
    assert len(rows)==1 and rows[0]["flags"]==[] and rows[0]["source"]==str(src)
    assert rows[0]["sourceBytes"]==41907 and src.stat().st_size==45084
    old=json.loads((a.original/"observation.json").read_text())
    old_diag=json.loads((a.original/"production.diagnostics.json").read_text())
    assert old["status"]=="blocked" and old["rc"]==1 and old["currentSourceBytes"]==45159
    assert not old["objectExists"] and not (a.original/"production.obj").exists() and old["argv"][0]==str(driver)
    assert old_diag["complete"] and old_diag["diagnosticCount"]==1 and not old_diag["accepted"]
    cause=old_diag["diagnostics"][0]
    assert cause["message"]=="undeclared name" and cause["location"]["line"]==276 and cause["location"]["column"]==24
    direct=json.loads((a.lookup_unit/"observation.json").read_text())
    assert direct["status"]=="accepted" and [v["rc"] for v in direct["actions"]]==[0,0,42]
    assert direct["actions"][0]["argv"][0]==str(driver) and direct["actions"][0]["objectBytes"]==47704
    assert direct["validatedCases"]["measuredQueries"]==268 and direct["validatedCases"]["actualComparisons"]==1885
    assert direct["validatedCases"]["maxComparisons"]==8 and direct["actualResource"]["queryWindowMaps"]==0
    assert direct["actualResource"]["queryWindowUnmaps"]==0 and direct["actualResource"]["unreleased"]==0
    helper=repo/"dev/src/gpu_compile/lowir_slot_region_lookup.hpp"
    assert helper.stat().st_size==1196 and "detail::find_checked_slot_region(regions,slot,offset)" in src.read_text()
    previous=json.loads((a.prior_lookup_original/"observation.json").read_text())
    previous_diag=json.loads((a.prior_lookup_original/"production.diagnostics.json").read_text())
    assert previous["status"]=="blocked" and previous["rc"]==1 and previous["currentSourceBytes"]==44993
    assert previous["argv"][0]==str(driver) and not previous["objectExists"] and not (a.prior_lookup_original/"production.obj").exists()
    assert previous_diag["complete"] and previous_diag["diagnosticCount"]==1 and not previous_diag["accepted"]
    cause=previous_diag["diagnostics"][0]
    assert cause["message"]=="no viable function for the call" and cause["location"]["line"]==369 and cause["location"]["column"]==21
    append=json.loads((a.append_unit/"observation.json").read_text())
    assert append["status"]=="accepted" and [v["rc"] for v in append["actions"]]==[0,0,42]
    assert append["actions"][0]["argv"][0]==str(driver) and append["actions"][0]["objectBytes"]==38064
    assert append["validatedCases"]["orderedPairs"]==192 and append["validatedCases"]["unchangedVectorStorage"]
    assert append["actualResource"]["maps"]==append["actualResource"]["unmaps"]==2
    assert append["actualResource"]["appendWindowMaps"]==append["actualResource"]["appendWindowUnmaps"]==0
    assert append["actualResource"]["unreleased"]==0
    append_helper=repo/"dev/src/gpu_compile/lowir_slot_call_observation.hpp"
    assert append_helper.stat().st_size==589
    content=src.read_text()
    assert "detail::append_slot_call_observation(out.array_view_calls,inst.ops[0].index,slot)" in content
    assert "detail::append_slot_call_observation(out.mutable_bool_calls,inst.ops[0].index,owner)" in content
    ad=json.loads((a.append_unit/"consumer.dependencies.json").read_text());ast=append_helper.stat()
    ah=[v for v in ad["inputs"] if Path(v["path"]).resolve()==append_helper.resolve()]
    assert len(ah)==1 and (ah[0]["device"],ah[0]["inode"],ah[0]["bytes"])==(ast.st_dev,ast.st_ino,ast.st_size)
    last=json.loads((a.prior_append_original/"observation.json").read_text())
    last_diag=json.loads((a.prior_append_original/"production.diagnostics.json").read_text())
    assert last["status"]=="blocked" and last["rc"]==1 and last["currentSourceBytes"]==45084
    assert last["argv"][0]==str(driver) and not last["objectExists"] and not (a.prior_append_original/"production.obj").exists()
    assert last_diag["complete"] and last_diag["diagnosticCount"]==1 and not last_diag["accepted"]
    cause=last_diag["diagnostics"][0]
    assert cause["message"]=="no member of that name" and cause["location"]["line"]==403 and cause["location"]["column"]==36
    tls=json.loads((a.tls_unit/"observation.json").read_text())
    assert tls["status"]=="accepted" and [v["rc"] for v in tls["actions"]]==[0,0,42]
    assert tls["actions"][0]["argv"][0]==str(driver) and tls["actions"][0]["objectBytes"]==63728
    tv=tls["validatedCases"];tr=tls["actualResource"]
    assert tv["presentMatches"]==tv["typeMismatches"]==tv["missingKeys"]==128 and tv["empty"]==1 and tv["storedEntries"]==4
    assert tv["nodeAndTypePreserved"] and tv["noInsertion"]
    assert tr["maps"]==tr["unmaps"]==5 and tr["queryWindowMaps"]==tr["queryWindowUnmaps"]==0 and tr["unreleased"]==0
    failed_setup=Path(tls["originalRefusal"]);setup=json.loads((failed_setup/"observation.json").read_text())
    assert setup["status"]=="blocked-consumer" and setup["actions"][0]["rc"]==1 and not (failed_setup/"consumer.obj").exists()
    tls_helper=repo/"dev/src/gpu_compile/lowir_slot_tls_type_match.hpp"
    assert tls_helper.stat().st_size==593 and "detail::matches_slot_tls_type(*tls,sym,inst.type)" in src.read_text()
    td=json.loads((a.tls_unit/"consumer.dependencies.json").read_text());tst=tls_helper.stat()
    th=[v for v in td["inputs"] if Path(v["path"]).resolve()==tls_helper.resolve()]
    assert len(th)==1 and (th[0]["device"],th[0]["inode"],th[0]["bytes"])==(tst.st_dev,tst.st_ino,tst.st_size)
    last_tls=json.loads((a.prior_tls_original/"observation.json").read_text())
    last_tls_diag=json.loads((a.prior_tls_original/"production.diagnostics.json").read_text())
    assert last_tls["status"]=="blocked" and last_tls["rc"]==1 and last_tls["currentSourceBytes"]==45151
    assert last_tls["argv"][0]==str(driver) and not last_tls["objectExists"] and not (a.prior_tls_original/"production.obj").exists()
    assert last_tls_diag["complete"] and last_tls_diag["diagnosticCount"]==1 and not last_tls_diag["accepted"]
    cause=last_tls_diag["diagnostics"][0]
    assert cause["message"]=="no viable function for the call" and cause["location"]["line"]==501 and cause["location"]["column"]==13
    part=json.loads((a.partition_unit/"observation.json").read_text())
    assert part["status"]=="accepted" and [v["rc"] for v in part["actions"]]==[0,0,42]
    assert part["actions"][0]["argv"][0]==str(driver) and part["actions"][0]["objectBytes"]==90928
    pv=part["validatedCases"];pr=part["actualResource"]
    assert pv["defaultOwnedGraphs"]==pv["unsupportedSentinel"]==pv["independentSlotPayloads"]==pv["independentOffsetPayloads"]==16 and pv["outerStoragePreserved"]
    assert pr["maps"]==pr["unmaps"]==33 and pr["appendWindowMaps"]==pr["appendWindowUnmaps"]==0 and pr["unreleased"]==0
    part_helper=repo/"dev/src/gpu_compile/lowir_slot_partition_append.hpp"
    assert part_helper.stat().st_size==475 and src.read_text().count("detail::append_empty_slot_init_partition(out.partitions);")==3
    pd=json.loads((a.partition_unit/"consumer.dependencies.json").read_text());pst=part_helper.stat()
    ph=[v for v in pd["inputs"] if Path(v["path"]).resolve()==part_helper.resolve()]
    assert len(ph)==1 and (ph[0]["device"],ph[0]["inode"],ph[0]["bytes"])==(pst.st_dev,pst.st_ino,pst.st_size)
    last_empty=json.loads((a.prior_empty_original/"observation.json").read_text())
    last_empty_diag=json.loads((a.prior_empty_original/"production.diagnostics.json").read_text())
    assert last_empty["status"]=="blocked" and last_empty["rc"]==1 and last_empty["currentSourceBytes"]==45275
    assert last_empty["argv"][0]==str(driver) and not last_empty["objectExists"] and not (a.prior_empty_original/"production.obj").exists()
    assert last_empty_diag["complete"] and last_empty_diag["diagnosticCount"]==1 and not last_empty_diag["accepted"]
    cause=last_empty_diag["diagnostics"][0]
    assert cause["message"]=="undeclared name" and cause["location"]["line"]==815 and cause["location"]["column"]==5
    order=json.loads((a.order_unit/"observation.json").read_text())
    assert order["status"]=="accepted" and [v["rc"] for v in order["actions"]]==[0,0,42]
    assert order["actions"][0]["argv"][0]==str(driver) and order["actions"][0]["objectBytes"]==56584
    ov=order["validatedCases"];ores=order["actualResource"]
    assert ov["reverseRows"]==132 and ov["equalKeyGroups"]==66 and ov["metadataOwnerIdentities"]==264
    assert ov["completeLocationIdentity"]==ov["rowMembership"]==132 and ov["measuredComparisons"]==1351
    assert ov["allocationFreeSort"] and ov["rowStoragePreserved"] and not ov["tieOrderingClaimed"]
    assert ores["maps"]==ores["unmaps"]==268 and ores["sortWindowMaps"]==ores["sortWindowUnmaps"]==0 and ores["unreleased"]==0
    order_helper=repo/"dev/src/gpu_compile/lowir_slot_init_diagnostic_order.hpp"
    assert order_helper.stat().st_size==2162 and "detail::order_slot_init_diagnostics(out);" in src.read_text()
    od=json.loads((a.order_unit/"consumer.dependencies.json").read_text());ost=order_helper.stat()
    oh=[v for v in od["inputs"] if Path(v["path"]).resolve()==order_helper.resolve()]
    assert len(oh)==1 and (oh[0]["device"],oh[0]["inode"],oh[0]["bytes"])==(ost.st_dev,ost.st_ino,ost.st_size)
    last_order=json.loads((a.prior_order_original/"observation.json").read_text())
    last_order_diag=json.loads((a.prior_order_original/"production.diagnostics.json").read_text())
    assert last_order["status"]=="blocked" and last_order["rc"]==1 and last_order["currentSourceBytes"]==45079
    assert last_order["argv"][0]==str(driver) and not last_order["objectExists"] and not (a.prior_order_original/"production.obj").exists()
    assert last_order_diag["complete"] and last_order_diag["diagnosticCount"]==1 and not last_order_diag["accepted"]
    cause=last_order_diag["diagnostics"][0]
    assert cause["message"]=="no viable function for the call" and cause["location"]["line"]==47 and cause["location"]["column"]==14
    assert cause["location"]["file"]==str(sdk/"sysroot/usr/lib/cxc/freestanding-memory/include/cx/unordered_table.hpp")
    assert cause["range"]["end"]["column"]==18
    count=json.loads((a.count_unit/"observation.json").read_text())
    assert count["status"]=="accepted" and [v["rc"] for v in count["actions"]]==[0,0,42]
    assert count["actions"][0]["argv"][0]==str(driver) and count["actions"][0]["objectBytes"]==60464
    cv=count["validatedCases"];cr=count["actualResource"]
    assert cv["newKeys"]==4 and cv["repeatUpdates"]==128 and cv["totalUpdates"]==132
    assert cv["loadCount"]==cv["storeCount"]==66 and cv["exactPerKeyCounts"] and cv["nodeIdentityPreserved"] and cv["bucketCountPreserved"]
    assert cr["maps"]==cr["unmaps"]==5 and cr["requestedBytes"]==547 and cr["unreleased"]==0
    assert cr["newKeyMaps"]==4 and cr["newKeyUnmaps"]==cr["repeatKeyMaps"]==cr["repeatKeyUnmaps"]==0
    count_helper=repo/"dev/src/gpu_compile/lowir_slot_tls_use_count.hpp"
    assert count_helper.stat().st_size==668 and "detail::record_slot_tls_use(out.tls_uses,aliases->tls_access[id],inst.op==Opcode::Load);" in src.read_text()
    cd=json.loads((a.count_unit/"consumer.dependencies.json").read_text());cst=count_helper.stat()
    ch=[v for v in cd["inputs"] if Path(v["path"]).resolve()==count_helper.resolve()]
    assert len(ch)==1 and (ch[0]["device"],ch[0]["inode"],ch[0]["bytes"])==(cst.st_dev,cst.st_ino,cst.st_size)
    dh=json.loads((a.lookup_unit/"consumer.dependencies.json").read_text())
    h=[v for v in dh["inputs"] if Path(v["path"]).resolve()==helper.resolve()]
    st=helper.stat();assert len(h)==1 and (h[0]["device"],h[0]["inode"],h[0]["bytes"])==(st.st_dev,st.st_ino,st.st_size)
    analyzer=json.loads((a.analyzer/"observation.json").read_text())
    imports=(a.analyzer/"production.imports.txt").read_text()
    assert analyzer["status"]=="production-compiled" and analyzer["rc"]==0 and not analyzer["typedProofAccepted"]
    assert (a.analyzer/"production.obj").stat().st_size==analyzer["objectBytes"]==1751472
    assert "U cxc::gpu_compile::lower_slot_init_partitions(" in imports
    assert "U cxc::gpu_compile::slot_init_partition_diagnostics(" in imports
    prior=json.loads((a.init_unit/"observation.json").read_text())
    assert prior["status"]=="accepted" and [x["rc"] for x in prior["actions"]]==[0,0,0]
    assert prior["actions"][0]["argv"][0]==str(driver) and prior["actions"][0]["retained"]
    assert prior["validatedCases"]["branchGraphNodes"]==9 and prior["validatedCases"]["branchRounds"]==5
    assert prior["validatedCases"]["linearGraphNodes"]==4 and prior["validatedCases"]["linearDiagnostics"]==0
    assert prior["actualResource"]["unreleased"]==0 and not prior["strict"] and not prior["gpu"]
    assert len(prior["retainedProviders"])==4 and "init_diagnostics(g, r)" in src.read_text()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    obj=out/"production.obj";dep=out/"production.dependencies.json";diag=out/"production.diagnostics.json";trace=out/"production.trace"
    argv=list(map(str,[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc",
        "-nostdinc++","-O0","-fno-strict-aliasing","-I",repo/"dev/src","--dependency-facts="+str(dep),
        "--diagnostic-facts="+str(diag),*rows[0]["flags"],"-c",src,"-o",obj]))
    t=time.monotonic_ns()
    q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,execveat,connect","-s","8192","-o",str(trace),*argv],
        cwd=repo/"dev",env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
    result={"scope":"actual-causal-slot-init-partitions-count-provider-ordinary-compile-only","priorInventory":str(a.inventory),
        "originalRefusal":str(a.original),"directLookupUnit":str(a.lookup_unit),"priorLookupOriginal":str(a.prior_lookup_original),"directAppendUnit":str(a.append_unit),"priorAppendOriginal":str(a.prior_append_original),"directTlsUnit":str(a.tls_unit),"priorTlsOriginal":str(a.prior_tls_original),"directPartitionUnit":str(a.partition_unit),"priorEmptyOriginal":str(a.prior_empty_original),"directOrderUnit":str(a.order_unit),"priorOrderOriginal":str(a.prior_order_original),"directCountUnit":str(a.count_unit),"sourceInventoryRow":rows[0],"currentSourceBytes":src.stat().st_size,"analyzerPrior":str(a.analyzer),"priorVerifiedInitUnit":str(a.init_unit),"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t,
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
        assert any(Path(v["path"]).resolve()==append_helper.resolve() and (v["device"],v["inode"],v["bytes"])==(ast.st_dev,ast.st_ino,ast.st_size) for v in d["inputs"])
        assert any(Path(v["path"]).resolve()==tls_helper.resolve() and (v["device"],v["inode"],v["bytes"])==(tst.st_dev,tst.st_ino,tst.st_size) for v in d["inputs"])
        assert any(Path(v["path"]).resolve()==part_helper.resolve() and (v["device"],v["inode"],v["bytes"])==(pst.st_dev,pst.st_ino,pst.st_size) for v in d["inputs"])
        assert any(Path(v["path"]).resolve()==order_helper.resolve() and (v["device"],v["inode"],v["bytes"])==(ost.st_dev,ost.st_ino,ost.st_size) for v in d["inputs"])
        assert any(Path(v["path"]).resolve()==count_helper.resolve() and (v["device"],v["inode"],v["bytes"])==(cst.st_dev,cst.st_ino,cst.st_size) for v in d["inputs"])
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"production.imports.txt").write_bytes(n.stdout)
        n=subprocess.run(["nm","--defined-only","-C",str(obj)],capture_output=True,check=True);(out/"production.defined.txt").write_bytes(n.stdout)
        assert " T cxc::gpu_compile::lower_slot_init_partitions(" in n.stdout.decode()
        assert " T cxc::gpu_compile::slot_init_partition_diagnostics(" in n.stdout.decode()
        result.update(status="production-compiled",objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
    return 0 if not q.returncode else 2
if __name__=="__main__":raise SystemExit(main())
