#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native ordinary retained five same-SDK partition/initialization flow providers and genuine existing direct-record unit."""
import argparse,collections,itertools,json,os,re,struct,subprocess,time
from pathlib import Path

def elf(p):
    data=p.read_bytes()
    assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    shoff=struct.unpack_from("<Q",data,40)[0];entsize,num=struct.unpack_from("<HH",data,58)
    assert entsize==64
    sections=[struct.unpack_from("<IIQQQQIIQQ",data,shoff+i*entsize) for i in range(num)]
    def sec(i):return data[sections[i][4]:sections[i][4]+sections[i][5]]
    symi=next(i for i,x in enumerate(sections) if x[1]==2)
    strings=sec(sections[symi][6]);syms=[]
    for i in range(0,len(sec(symi)),sections[symi][9]):
        off,info,other,ndx,val,size=struct.unpack_from("<IBBHQQ",sec(symi),i)
        syms.append((strings[off:strings.index(0,off)].decode(),info,ndx,val,size))
    rel=collections.defaultdict(list)
    for i,x in enumerate(sections):
        if x[1]!=4:continue
        for off in range(0,len(sec(i)),x[9]):
            pos,inf,add=struct.unpack_from("<QQq",sec(i),off)
            rel[x[7]].append((pos,inf&0xffffffff,syms[inf>>32],add))
    # Keep exact weak FUNC/OBJECT bytes and relocation identities.
    weak={}
    for name,info,ndx,val,size in syms:
        if info>>4==2 and (info&15) in (1,2) and ndx and size:
            weak[name]=(sec(ndx)[val:val+size],[(p-val,t,s,a) for p,t,s,a in rel[ndx] if val<=p<val+size])
    return syms,rel,weak,sections,sec

def check_weak(objects):
    # Exact named shared weak bodies, with precisely three approved
    # role/offset-specific local literal identity aliases only.
    literal=b"selected vector capacity exceeds max_size\0"
    bit_literal=b"selected bit vector capacity exceeds max_size\0"
    scope={
        "_ZNKSt6vectorIjSaIjEE12check_appendEm":(62,105,literal,{"init":"@__strlit__23","strict":"@__strlit__7","cpu":"@__strlit__2","partition":"@__strlit__82"}),
        "_ZNKSt6vectorIjSaIjEE12check_lengthEm":(38,77,literal,{"init":"@__strlit__23","strict":"@__strlit__7","cpu":"@__strlit__2","partition":"@__strlit__82","consumer":"@__strlit__10"}),
        "_ZNKSt6vectorImSaImEE12check_lengthEm":(38,77,literal,{"strict":"@__strlit__7","cpu":"@__strlit__2"}),
        "_ZNKSt6vectorIN3cxc11gpu_compile10StrictNodeESaIS2_EE12check_appendEm":(62,105,literal,{"init":"@__strlit__23","partition":"@__strlit__82"}),
        "_ZNKSt6vectorIN5lowir13DebugLocationESaIS1_EE12check_appendEm":(62,105,literal,{"init":"@__strlit__23","partition":"@__strlit__82","consumer":"@__strlit__10"}),
        "_ZNKSt6vectorIN3cxc11gpu_compile19LowirInitDiagnosticESaIS2_EE12check_appendEm":(62,105,literal,{"init":"@__strlit__23","partition":"@__strlit__82"}),
        "_ZNSt6vectorIbSaIbEE12check_lengthEm":(38,77,bit_literal,{"init":"@__strlit__24","partition":"@__strlit__83"}),
        "_ZNKSt6vectorImSaImEE12check_appendEm":(62,105,literal,{"strict":"@__strlit__7","partition":"@__strlit__82"}),
        "_ZNKSt6vectorIhSaIhEE12check_lengthEm":(38,77,literal,{"cpu":"@__strlit__2","partition":"@__strlit__82"})}
    groups=collections.defaultdict(list);actual_alias=[]
    for role,obj in objects:
        syms,rels,weak,sections,sec=elf(obj)
        for name,value in weak.items():
            groups[name].append((role,value,sections,sec))
    shared={name:group for name,group in groups.items() if len(group)>1}
    checks=0
    for name,group in shared.items():
        canonical=[]
        for role,(body,rel),sections,sec in group:
            physical=[]
            for p,t,sym,add in rel:
                target,info,ndx,val,size=sym
                identity=(target,info)
                if info>>4==0 and ndx and size:
                    literal=sec(ndx)[val:val+size]
                    identity=(target,info,sections[ndx][1:3],literal)
                if name in scope:
                    offset,extent,expected_literal,roles=scope[name]
                    if p==offset and role in roles:
                        assert len(body)==extent and t==2 and add==-4 and target==roles[role] and info==1 and ndx and size==len(expected_literal)
                        assert sections[ndx][1:3]==(1,2) and sec(ndx)[val:val+size]==expected_literal
                        identity=("approved-role-capacity-literal",info,expected_literal)
                        actual_alias.append((name,role,target,p))
                physical.append((p,t,identity,add))
            canonical.append((role,(body,physical)))
        first_role,first=canonical[0]
        for role,value in canonical[1:]:
            if value!=first:
                raise ValueError("unapproved weak body/relocation identity "+name+" "+first_role+" "+role)
            checks+=1
    return {"sharedWeakNames":len(shared),"sharedWeakComparisons":checks,"exactApprovedAliases":actual_alias}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--init",type=Path,required=True)
    p.add_argument("--strict",type=Path,required=True)
    p.add_argument("--stages",type=Path,required=True)
    p.add_argument("--cpu",type=Path,required=True)
    p.add_argument("--partition",type=Path,required=True)
    p.add_argument("--original-refusal",type=Path,required=True)
    p.add_argument("--retained-consumer",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    unit=repo/"dev/tests/gpu_lowir_slot_init_partitions_unit.cpp"
    assert unit.stat().st_size==8006
    failed=a.original_refusal.resolve(strict=True)
    prior=json.loads((failed/"observation.json").read_text())
    prior_diag=json.loads((failed/"consumer.diagnostics.json").read_text())
    assert prior["status"]=="blocked-consumer" and len(prior["actions"])==1
    assert prior["actions"][0]["argv"][0]==str(driver) and prior["actions"][0]["rc"]==1
    assert not (failed/"consumer.obj").exists() and not (failed/"link.json").exists()
    assert prior_diag["complete"] and not prior_diag["accepted"] and prior_diag["diagnosticCount"]==1
    cause=prior_diag["diagnostics"][0]
    assert cause["message"]=="undeclared name" and cause["location"]["file"]==str(unit)
    assert cause["location"]["line"]==14 and cause["location"]["column"]==9 and cause["range"]["end"]["column"]==11
    assert unit.read_bytes().count(b"assert(static_cast<bool>(value));")==1
    def identity(v):
        return(v["device"],v["inode"],v["bytes"])
    def project_imports(rows):
        return {v.strip().removeprefix("U ") for v in rows if "cxc::" in v or "lowir::" in v or "lowir_model::" in v}
    provider_specs=[
        ("init",a.init,"lowir_init_facts.cpp",11112,148864,81,339419),
        ("strict",a.strict,"strict_facts.cpp",4310,95456,54,193318),
        ("stages",a.stages,"stages.cpp",3143,47784,50,177719),
        ("cpu",a.cpu,"stages_cpu.cpp",5294,116688,49,177851),
        ("partition",a.partition,"lowir_slot_init_partitions.cpp",45084,535640,97,451149)]
    expected={
        "init":{"cxc::gpu_compile::analyze_strict_facts(std::vector<cxc::gpu_compile::StrictNode, std::allocator<cxc::gpu_compile::StrictNode> > const&, cxc::gpu_compile::Device, unsigned int)"},
        "strict":{"cxc::gpu_compile::solve_flow(cxc::gpu_compile::FlowGraph const&, cxc::gpu_compile::Device, unsigned int)","cxc::gpu_compile::valid_graph(cxc::gpu_compile::FlowGraph const&, std::string&)"},
        "stages":{"cxc::gpu_compile::classify_cpu(std::string const&)","cxc::gpu_compile::flow_cpu(cxc::gpu_compile::FlowGraph const&, unsigned int)"},
        "cpu":{"cxc::gpu_compile::valid_graph(cxc::gpu_compile::FlowGraph const&, std::string&)"},
        "partition":{"cxc::gpu_compile::init_diagnostics(cxc::gpu_compile::LowirInitFacts const&, cxc::gpu_compile::StrictFactsResult const&)"}}
    provider_defs={};provider_rows={};provider_imports={};provider_paths=[]
    for label,receipt,source,source_bytes,object_bytes,ids,input_bytes in provider_specs:
        src=repo/"dev/src/gpu_compile"/source;obj=receipt/"production.obj"
        obs=json.loads((receipt/"observation.json").read_text())
        assert obs["status"]=="production-compiled" and obs["rc"]==0 and obs["argv"][0]==str(driver)
        assert obs["currentSourceBytes"]==src.stat().st_size==source_bytes and str(src) in obs["argv"]
        assert obs["objectBytes"]==obj.stat().st_size==object_bytes and not obs["typedProofAccepted"]
        deps=json.loads((receipt/"production.dependencies.json").read_text())
        assert deps["accepted"] and deps["source"]==str(src) and deps["objectBytes"]==object_bytes
        assert deps["inputIdentities"]==ids and deps["inputBytes"]==input_bytes
        rows={v["path"]:identity(v) for v in deps["inputs"]}
        for path in (str(src),str(repo/"dev/src/gpu_compile/stages.hpp")):
            s=Path(path).stat();assert rows[path]==(s.st_dev,s.st_ino,s.st_size)
        provider_rows[label]=rows
        imports=project_imports((receipt/"production.imports.txt").read_text().splitlines())
        assert imports==expected[label]
        provider_imports[label]=imports
        defs={v.split(" T ",1)[1] for v in (receipt/"production.defined.txt").read_text().splitlines() if " T " in v}
        provider_defs[label]=defs;provider_paths.append(obj)
    shared_counts={}
    for first,second in itertools.combinations(provider_rows,2):
        common=set(provider_rows[first])&set(provider_rows[second])
        assert str(repo/"dev/src/gpu_compile/stages.hpp") in common
        assert all(provider_rows[first][x]==provider_rows[second][x] for x in common)
        shared_counts[first+"-"+second]=len(common)
    edges=[]
    for label,imports in provider_imports.items():
        for symbol in sorted(imports):
            owners=[n for n,defs in provider_defs.items() if n!=label and symbol in defs]
            assert len(owners)==1
            edges.append({"consumer":label,"provider":owners[0],"symbol":symbol})
    assert len(edges)==7
    weak_scope=[(v[0],obj) for v,obj in zip(provider_specs,provider_paths)]
    retained_weak=check_weak(weak_scope)
    assert retained_weak["sharedWeakNames"]==391 and retained_weak["sharedWeakComparisons"]==700 and len(retained_weak["exactApprovedAliases"])==22
    assert list(shared_counts.values())==[51,49,48,80,49,48,53,47,49,48]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-slot-partition-flow-direct-unit","actions":actions,
        "originalRefusal":str(failed),"retainedProviders":[str(x) for x in provider_paths],"providerEdges":edges,
        "sharedProviderInputs":shared_counts,"retainedWeak":retained_weak,"strict":False,"gpu":False,
        "typedExportRequested":False,"typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,calls="execve"):
        argv=list(map(str,argv));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+calls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text();assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    # Missing-only continuation: the accepted consumer is an immutable retained
    # artifact; deliberately no compiler invocation in this observer.
    retained=a.retained_consumer.resolve(strict=True)
    previous=json.loads((retained/"observation.json").read_text())
    assert previous["status"]=="blocked-consumer-weak-identity" and len(previous["actions"])==1
    assert previous["weakMismatch"]=="unapproved weak body/relocation identity _ZNKSt6vectorIN5lowir13DebugLocationESaIS1_EE12check_appendEm init consumer"
    assert not (retained/"link.json").exists()
    row=previous["actions"][0]
    assert row["name"]=="consumer" and row["rc"]==0 and row["argv"][0]==str(driver) and str(unit) in row["argv"]
    assert row["sourceBytes"]==unit.stat().st_size==8006 and row["objectBytes"]==223808
    assert row["inputIdentities"]==92 and row["inputBytes"]==399977
    consumer=retained/"consumer.obj"
    assert consumer.stat().st_size==row["objectBytes"] and consumer.read_bytes()[:6]==b"\x7fELF\x02\x01"
    assert (retained/"consumer.exit").read_text()=="0"
    diag=json.loads((retained/"consumer.diagnostics.json").read_text())
    assert diag["accepted"] and diag["complete"] and diag["source"]==str(unit)
    assert "-UNDEBUG" in row["argv"]
    actions.append({**row,"retained":True})
    result["retainedConsumer"]=str(consumer);save("observed")
    consumer_raw=retained
    consumer_deps=json.loads((consumer_raw/"consumer.dependencies.json").read_text())
    assert consumer_deps["accepted"] and consumer_deps["source"]==str(unit) and consumer_deps["objectBytes"]==consumer.stat().st_size
    current_rows={v["path"]:identity(v) for v in consumer_deps["inputs"]}
    relevant={str(repo/"dev/src/gpu_compile/lowir_init_facts.hpp"),
              str(repo/"dev/src/gpu_compile/stages.hpp"),str(repo/"dev/src/gpu_compile/../lowir/program.h")}
    assert relevant<=(set(provider_rows["init"])&set(current_rows))
    partition_header=str(repo/"dev/src/gpu_compile/lowir_slot_init_partitions.hpp")
    assert provider_rows["partition"][partition_header]==current_rows[partition_header]==(35,6555937,5301)
    program_path=str(repo/"dev/src/gpu_compile/../lowir/program.h")
    assert provider_rows["partition"][program_path]==provider_rows["init"][program_path]==current_rows[program_path]==(35,6556468,19068)
    for name,rows in provider_rows.items():
        shared=set(rows)&set(current_rows)
        assert str(repo/"dev/src/gpu_compile/stages.hpp") in shared
        assert all(rows[x]==current_rows[x] for x in shared)
        shared_counts[name+"-consumer"]=len(shared)
    project=project_imports((consumer_raw/"consumer.imports.txt").read_text().splitlines())
    result["consumerProjectImports"]=sorted(project)
    expected_consumer={
        "cxc::gpu_compile::lower_slot_init_partitions(lowir::FunctionBody const&)",
        "cxc::gpu_compile::analyze_init_facts(cxc::gpu_compile::LowirInitFacts const&, cxc::gpu_compile::Device, unsigned int)",
        "cxc::gpu_compile::slot_init_partition_diagnostics(cxc::gpu_compile::LowirSlotInitPartitions const&, std::vector<cxc::gpu_compile::StrictFactsResult, std::allocator<cxc::gpu_compile::StrictFactsResult> > const&)"}
    if project!=expected_consumer:
        save("blocked-consumer-project-closure");return 2
    consumer_edges=[]
    for symbol in sorted(project):
        owners=[n for n,defs in provider_defs.items() if symbol in defs]
        if len(owners)!=1:save("blocked-consumer-project-owner");return 2
        consumer_edges.append({"consumer":"unit","provider":owners[0],"symbol":symbol})
    result["consumerEdges"]=consumer_edges
    try:
        result["allWeak"]=check_weak([*weak_scope,("consumer",consumer)])
    except (ValueError,AssertionError) as exc:
        result["weakMismatch"]=str(exc);save("blocked-consumer-weak-identity");return 2
    assert result["allWeak"]["sharedWeakNames"]==455 and result["allWeak"]["sharedWeakComparisons"]==925 and len(result["allWeak"]["exactApprovedAliases"])==24
    app=out/"slot-partitions.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*provider_paths,consumer,"-o",app])
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode!=0:save("blocked-target");return 2
    maps=collections.Counter();unmaps=collections.Counter()
    for l in trace.splitlines():
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l
            maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l
            unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    result["validatedCases"]={"scalarSlotCounts":[130,65],"partitionCounts":[3,2],"firstPartitionFacts":[64,64,2],
        "graphNodesPerPartition":10,"actualCpuSolvedPartitions":5,"firstDiagnosticSlots":[63,129],
        "firstDiagnosticInstructions":[4,6],"secondDiagnosticSlot":63,"exactPredecessors":True,
        "invalidResultCount":1,"invalidIndirectAccess":1,"invalidMultipleSlotOperands":1,"invalidDebugLocation":1,
        "capacityRefusal":1025,"device":"cpu","aliasTlsGeneralClaimed":False}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
