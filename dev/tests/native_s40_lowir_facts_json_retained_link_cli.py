#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual full production LowIR facts serializer, selected Native counted output."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path

def expected_empty():
    # The existing written schema and default real record values, not a new
    # generated baseline. Explicit physical order and compact JSON bytes.
    return {
        "schema":"cxc.gpu-stage.v1","stage":"lowir-facts","factsSchema":"cxc.lowir-facts.v1",
        "ok":True,"complete":True,"optimizationChanged":False,"loweringDevice":"cpu",
        "requested":"cpu","target":"linux","input":"empty",
        "callGraph":{"functions":[],"edges":[],"components":[]},
        "callArgumentOrigins":{"arguments":[],"issues":[]},"callEffectCoverage":[],
        "directCallConstants":[],"directReturnAliases":[],"unwindCalls":[],
        "interproceduralEffects":{"scope":"program-local-direct-definitions","identity":"lowir-symbol-id",
            "propagation":"scc-definition-closure","instructionScope":"all-laid-out-blocks",
            "executionDevice":"cpu","optimizationChanged":False,"bodyCoverageComplete":True,
            "allNonlocalCallsHaveBoundary":True,"unavailableDefinitions":[],"functions":[],"calls":[]},
        "functions":[]}

def verify_output(data):
    lines=data.splitlines(keepends=True)
    assert len(lines)==6 and all(lines[i]==lines[i+1] for i in (0,2,4))
    expected=(json.dumps(expected_empty(),ensure_ascii=False,separators=(",",":"))+"\n").encode()
    assert lines[0]==expected
    rich=json.loads(lines[2]);assert set(rich)==set(expected_empty())
    text='A"\\\n\r\t\b\f\x00é'
    escaped=b'A\\"\\\\\\n\\r\\t\\u0008\\u000c\\u0000\xc3\xa9'
    assert rich["input"]==text and b'"input":"'+escaped+b'"' in lines[2]
    assert rich["ok"] is True and rich["complete"] is False and rich["optimizationChanged"] is False
    assert rich["directCallConstants"]==[{"caller":9,"callee":None,"instruction":17,"ordinal":1,
        "state":0,"temporary":3,"value":18446744073709551615}]
    assert len(rich["functions"])==2
    fact=rich["functions"][0]
    assert fact["name"]==text and fact["symbol"]==9 and fact["signature"]==2
    assert fact["location"]=={"file":text,"line":12,"column":4}
    assert fact["liveAliases"]=={
        "status":"computed","requested":"cpu","device":"cpu","attempted":True,"completed":True,
        "fallback":False,"advisory":True,"rows":[{"instruction":7,"temporary":8,"slot":2,"reason":3,
            "line":42,"column":5,"columnUnit":"byte","source":text}]}
    assert fact["signedRanges"]==[{"temporary":0,"width":64,"minimum":-9223372036854775808,"maximum":9223372036854775807}]
    assert fact["valueIntervals"]==[{"temporary":0,"width":64,"minimumUnsigned":0,"maximumUnsigned":18446744073709551615}]
    assert fact["copyLifetimeEffects"]==[
        {"instruction":31,"zeroInit":False,"sourceRange":{"slot":4},"destinationRange":{"slot":6},"line":51,"column":2},
        {"instruction":32,"zeroInit":False,"sourceRange":{"slot":4,"offset":8,"bytes":4},
         "destinationRange":{"slot":6,"offset":2,"bytes":4},"sameSlot":False,"sameRange":False,
         "completeSlotInitialization":False,"line":52,"column":3},
        {"instruction":33,"zeroInit":True,"sourceRange":{"slot":None},"destinationRange":{"slot":7,"offset":0,"bytes":16},
         "completeSlotInitialization":True,"line":53,"column":4}]
    use_def=fact["useDef"]
    assert use_def["instructionIds"]==[17,23] and use_def["parameterIds"]==[2,7]
    assert use_def["uses"]==[
        {"value":2,"instruction":23,"definition":17,"definitionKind":"instruction"},
        {"value":7,"instruction":17,"definition":None,"definitionKind":"parameter"},
        {"value":9,"instruction":None,"definition":None,"definitionKind":"unresolved"}]
    assert use_def["useOffsets"]==[0,1,1] and use_def["useIndices"]==[0]
    assert fact["nativeStrictLifetime"]=={
        "scope":"local-stack-epoch","status":"proven-violation",
        "provenViolationCount":1,"advisoryCount":0,"unsupportedCount":0,
        "findings":[{"kind":"proven-violation","code":"lowir.stack_lifetime.proven_direct_access_after_restore",
            "source":text,"line":61,"column":5,"columnUnit":"byte",
            "detail":"Direct stack allocation access occurs after stack restore in the same straight-line block with a known invalid exact epoch",
            "instruction":42,"allocation":11,"restore":30}]}
    mixed=fact["mixedAtomicAccesses"]
    assert mixed["unknownAtomicOrigins"]==[{"instruction":71,"temporary":5},{"instruction":72,"temporary":None}]
    assert mixed["unknownPlainOrigins"]==[{"instruction":73,"temporary":6}]
    assert fact["integerFaults"]=={"status":"computed","advisory":True,"execution":"cpu","reachability":"unknown",
        "records":[{"kind":"divide-by-zero","instruction":74,"block":3,"width":32,
            "lhs":{"kind":"unknown","bits":None},"rhs":{"kind":"literal","bits":0},
            "line":71,"column":2,"columnUnit":"byte","source":text},
            {"kind":"shift-count-outside-width","instruction":75,"block":3,"width":64,
            "lhs":{"kind":"constant-fact","bits":7},"rhs":{"kind":"literal","bits":64},
            "line":72,"column":3,"columnUnit":"byte","source":text}]}
    empty_fact=rich["functions"][1]
    assert empty_fact["name"]=="empty-observations"
    assert empty_fact["mixedAtomicAccesses"]["unknownAtomicOrigins"]==[]
    assert empty_fact["mixedAtomicAccesses"]["unknownPlainOrigins"]==[]
    assert empty_fact["integerFaults"]["records"]==[]
    # The original raw-byte policy does not fabricate replacement Unicode.
    # Only the empty document's input value differs; exact raw high byte retained.
    raw_expected=expected.replace(b'"input":"empty"',b'"input":"\xff"')
    assert lines[4]==raw_expected
    return {"completeEmptyBytes":len(lines[0]),"richBytes":len(lines[2]),"rawHighBytes":len(lines[4]),
            "pairedDocuments":3,"copyLifetimeObservationCases":3,"useDefClassificationCases":3,"precomputedPolicyFindingCases":1,"nestedUnknownRows":3,"integerOperandRows":2,"nestedCapRefusals":4,"boundedExactShortZeroCases":9,"actualTotalOutputBytes":len(data)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--production",type=Path,required=True)
    p.add_argument("--providers",type=Path,required=True)
    p.add_argument("--policy-split",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];out=a.directory.resolve()
    prior=json.loads((a.production/"observation.json").read_text());retained=a.production/"production.obj"
    assert prior["status"]=="production-compiled" and prior["rc"]==0 and prior["argv"][0]==str(driver)
    assert prior["objectBytes"]==retained.stat().st_size
    obj=retained.read_bytes();assert obj[:6]==b"\x7fELF\x02\x01" and int.from_bytes(obj[16:18],"little")==1
    providers=json.loads((a.providers/"observation.json").read_text())
    split=json.loads((a.policy_split/"observation.json").read_text())
    assert providers["status"]=="providers-compiled" and split["status"]=="policy-split-compiled"
    type_record=providers["actions"][0]; policy_record=split["actions"][0]
    assert type_record["name"]=="type-columns" and policy_record["name"]=="lifetime-policy"
    for rec,path in ((type_record,a.providers/"type-columns.obj"),(policy_record,a.policy_split/"lifetime-policy.obj")):
        assert rec["rc"]==0 and rec["argv"][0]==str(driver) and rec["objectBytes"]==path.stat().st_size
        assert all(" U cxc::gpu_compile::" not in line for line in rec["undefinedImports"])
    # The actual adapter is independently compile-proven but not a writer input.
    # It retains the real detector import; no hidden substitute.
    adapter=split["actions"][1]
    assert adapter["rc"]==0 and any("lowir_stack_epoch_accesses" in line for line in adapter["undefinedImports"])
    out.mkdir(parents=True,exist_ok=False);actions=[];products=[retained,a.providers/"type-columns.obj",a.policy_split/"lifetime-policy.obj"]
    result={"scope":"actual-ordinary-native-cpu-full-lowir-facts-counted-json-writer",
        "retained":prior,"retainedTypeColumns":type_record,"retainedPolicy":policy_record,"adapterNotLinked":True,"actions":actions,"strict":False,"gpu":False,"analyzerRecomputed":False,
        "fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,tracecalls):
        argv=list(map(str,argv));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+tracecalls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    # Reuse the actual writer and both matching accepted project providers.
    # Compile only the actual rich consumer before the real internal link.
    for label,src in (("consumer",repo/"dev/tests/fixtures/native_lowir_facts_json/main.cpp"),):
        dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json");obj=out/(label+".obj")
        q,_=run(label,[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj],"execve")
        if q.returncode:assert not obj.exists();save("blocked-"+label);return 2
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        products.append(obj);save("observed")
    app=out/"lowir-facts-json.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*products,"-o",app],"execve")
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    owned=out/"read-only-input.bin";before=b"unchanged-own-input\x00\n";owned.write_bytes(before)
    q,trace=run("target",[app,owned],"execve,mmap,munmap,openat,close,read,write")
    if q.returncode!=42:save("blocked-target");return 2
    assert not q.stderr and owned.read_bytes()==before
    result["verifiedBytes"]=verify_output(q.stdout)
    maps=collections.Counter();unmaps=collections.Counter()
    for l in trace.splitlines():
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l;maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l;unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0,
        "writes":sum("write(" in l for l in trace.splitlines()),
        "opens":sum("openat(" in l for l in trace.splitlines()),"ownedPriorUnchanged":True}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
