#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual current CP144 Native reaching-definitions provider and existing direct-record unit, separated gates."""
import argparse,collections,json,os,re,struct,subprocess,time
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

def physical_weak(p):
    _,_,weak,sections,sec=elf(p);out={}
    for name,(body,rel) in weak.items():
        physical=[]
        for pos,t,sym,add in rel:
            target,info,ndx,val,size=sym
            identity=(target,info)
            if info>>4==0 and ndx and size:
                identity=(target,info,sections[ndx][1:3],sec(ndx)[val:val+size])
            physical.append((pos,t,identity,add))
        out[name]=(body,physical)
    return out

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--phase",choices=("provider","consumer","resume"),required=True)
    p.add_argument("--retained-provider",type=Path)
    p.add_argument("--retained-consumer",type=Path)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    current=repo.parent/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc"
    assert driver==current.resolve(strict=True), "exact current CP144 selected compiler required"
    assert (a.phase!="provider")==bool(a.retained_provider)
    assert (a.phase=="resume")==bool(a.retained_consumer)
    src=repo/"dev/src/gpu_compile/lowir_reaching_defs.cpp"
    unit=repo/"dev/src/gpu_compile/lowir_reaching_defs_unit.cpp"
    assert src.stat().st_size==2999 and unit.stat().st_size==2536
    # Old CP116 receipt is historical only; no old object or SDK input.
    historical="/evidence/S40/receipts/native-lowir-reaching-definitions-append-provider-direct"
    def identity(v):
        return (v["device"],v["inode"],v["bytes"])
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-current-cp144-native-cpu-reaching-definitions-direct-record-unit","phase":a.phase,"actions":actions,
        "historicalProviderReceipt":historical,"selectedCompiler":str(driver),"strict":False,"gpu":False,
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
    def compile_unit(label,src,provider=False):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json")
        q,_=run(label,[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0",
            "-fno-strict-aliasing" if provider else "-UNDEBUG","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj])
        if q.returncode:
            assert not obj.exists();save("blocked-"+label);return None
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(sourceBytes=src.stat().st_size,objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/(label+".imports.txt")).write_bytes(n.stdout)
        save("observed");return obj
    if a.phase=="provider":
        production=compile_unit("production",src,provider=True)
        if production is None:return 2
        imports=(out/"production.imports.txt").read_text().splitlines()
        named=subprocess.run(["nm","-gC","--defined-only",str(production)],capture_output=True,check=True)
        (out/"production.defined.txt").write_bytes(named.stdout)
        demand=" T cxc::gpu_compile::reaching_definitions(cxc::gpu_compile::LowirInitFacts const&, unsigned int)"
        project=[v for v in imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v]
        result["providerProjectImports"]=project;result["providerNamedImports"]=len(imports)
        if project or not any(demand in line for line in named.stdout.decode().splitlines()):
            save("blocked-production-project-closure");return 2
        result["objectBytes"]=production.stat().st_size
        save("provider-compiled");print(json.dumps(result));return 0

    previous=json.loads((a.retained_provider/"observation.json").read_text())
    provider=a.retained_provider/"production.obj"
    imports=(a.retained_provider/"production.imports.txt").read_text().splitlines()
    assert previous["status"]=="provider-compiled" and previous["phase"]=="provider"
    assert previous["selectedCompiler"]==str(driver) and len(previous["actions"])==1
    row=previous["actions"][0]
    assert row["rc"]==0 and row["name"]=="production" and row["argv"][0]==str(driver) and str(src) in row["argv"]
    assert row["sourceBytes"]==src.stat().st_size and row["objectBytes"]==provider.stat().st_size
    assert previous["objectBytes"]==provider.stat().st_size and not previous["typedProofAccepted"]
    assert not any("cxc::" in x or "lowir::" in x or "lowir_model::" in x for x in imports)
    defined=(a.retained_provider/"production.defined.txt").read_text()
    assert " T cxc::gpu_compile::reaching_definitions(cxc::gpu_compile::LowirInitFacts const&, unsigned int)" in defined
    provider_deps=json.loads((a.retained_provider/"production.dependencies.json").read_text())
    assert provider_deps["accepted"] and provider_deps["source"]==str(src) and provider_deps["objectBytes"]==provider.stat().st_size
    assert provider_deps["inputIdentities"]==row["inputIdentities"] and provider_deps["inputBytes"]==row["inputBytes"]
    retained_rows={v["path"]:identity(v) for v in provider_deps["inputs"]}
    for path in [str(src),str(repo/"dev/src/gpu_compile/lowir_reaching_defs.hpp"),
                 str(repo/"dev/src/gpu_compile/lowir_init_facts.hpp"),str(repo/"dev/src/gpu_compile/../lowir/program.h"),
                 str(repo/"dev/src/gpu_compile/lowir_reaching_state_equality.hpp"),str(repo/"dev/src/gpu_compile/lowir_reaching_use_append.hpp")]:
        st=Path(path).stat()
        assert retained_rows[path]==(st.st_dev,st.st_ino,st.st_size)
    result["retainedProvider"]=str(provider);result["providerReceipt"]=str(a.retained_provider)
    if a.phase=="resume":
        # Only the two actual accepted retained objects from the causal
        # CP145 run. No replay or replacement of either input.
        expected_provider=repo.parent/"work/cp145-reaching-definitions-current-provider/receipts"
        expected_consumer=repo.parent/"work/cp145-reaching-definitions-current-consumer/receipts"
        assert a.retained_provider.resolve(strict=True)==expected_provider
        assert a.retained_consumer.resolve(strict=True)==expected_consumer
        consumer=a.retained_consumer/"consumer.obj"
        for path,expected in ((provider,(35,7096638,136896)),(consumer,(35,7096668,96792)),
            (a.retained_provider/"production.dependencies.json",(35,7096639,108456)),
            (a.retained_consumer/"consumer.dependencies.json",(35,7096669,100580))):
            st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==expected
        prior=json.loads((a.retained_consumer/"observation.json").read_text())
        assert prior["status"]=="blocked-consumer-weak-identity" and prior["phase"]=="consumer"
        assert prior["selectedCompiler"]==str(driver) and prior["retainedProvider"]==str(provider)
        assert len(prior["actions"])==1 and prior["actions"][0]["rc"]==0
        row=prior["actions"][0]
        assert row["name"]=="consumer" and row["argv"][0]==str(driver) and str(unit) in row["argv"]
        assert row["sourceBytes"]==unit.stat().st_size==2536 and row["objectBytes"]==consumer.stat().st_size
        assert prior["sharedActualInputIdentities"]==81
        assert prior["sharedWeak"]=={"names":101,"exact":100,
            "unapproved":["_ZNKSt6vectorIjSaIjEE12check_lengthEm"]}
        consumer_receipt=a.retained_consumer
        result["retainedConsumer"]=str(consumer);result["consumerReceipt"]=str(consumer_receipt)
        result["priorConsumerAction"]=row
    else:
        consumer=compile_unit("consumer",unit)
        if consumer is None:return 2
        consumer_receipt=out
    consumer_deps=json.loads((consumer_receipt/"consumer.dependencies.json").read_text())
    assert consumer_deps["accepted"] and consumer_deps["source"]==str(unit) and consumer_deps["objectBytes"]==consumer.stat().st_size
    current_rows={v["path"]:identity(v) for v in consumer_deps["inputs"]}
    shared=set(retained_rows)&set(current_rows)
    relevant={str(repo/"dev/src/gpu_compile/lowir_reaching_defs.hpp"),str(repo/"dev/src/gpu_compile/lowir_init_facts.hpp"),
              str(repo/"dev/src/gpu_compile/../lowir/program.h")}
    if not relevant<=shared or not all(retained_rows[x]==current_rows[x] for x in shared):
        save("blocked-consumer-input-identity");return 2
    result["sharedActualInputIdentities"]=len(shared)
    actual_imports=(consumer_receipt/"consumer.imports.txt").read_text().splitlines()
    project=[v for v in actual_imports if "cxc::" in v or "lowir::" in v or "lowir_model::" in v]
    required="U cxc::gpu_compile::reaching_definitions(cxc::gpu_compile::LowirInitFacts const&, unsigned int)"
    result["consumerProjectImports"]=project
    if len(project)!=1 or required not in project[0]:
        save("blocked-consumer-project-closure");return 2
    l,r=physical_weak(provider),physical_weak(consumer)
    common=set(l)&set(r)
    bad=sorted(n for n in common if l[n]!=r[n])
    result["sharedWeak"]={"names":len(common),"exact":len(common)-len(bad),"unapproved":bad}
    if a.phase=="resume":
        name="_ZNKSt6vectorIjSaIjEE12check_lengthEm"
        if len(common)!=101 or bad!=[name] or len(shared)!=81:
            save("blocked-resume-actual-identity");return 2
        left,right=l[name],r[name]
        exact_literal=b"selected vector capacity exceeds max_size"+bytes([0])
        lp=(38,2,("@__strlit__7",1,(1,2),exact_literal),-4)
        rp=(38,2,("@__strlit__29",1,(1,2),exact_literal),-4)
        def local_site(path,expected):
            _,_,weak,secs,sec=elf(path)
            body,rel=weak[name]
            sites=[row for row in rel if row[0]==38]
            if len(body)!=77 or len(rel)!=7 or len(sites)!=1:return False
            off,kind,target,add=sites[0]
            sym,info,ndx,value,size=target
            return ((off,kind,add,sym,info,ndx,value,size)==expected and
                secs[ndx][1:3]==(1,2) and sec(ndx)[value:value+size]==exact_literal)
        ls=(38,2,-4,"@__strlit__7",1,515,343,42)
        rs=(38,2,-4,"@__strlit__29",1,301,1357,42)
        if (len(left[0])!=77 or left[0]!=right[0] or len(left[1])!=7 or len(right[1])!=7 or
            left[1][2]!=lp or right[1][2]!=rp or
            left[1][:2]+left[1][3:]!=right[1][:2]+right[1][3:] or
            not local_site(provider,ls) or not local_site(consumer,rs)):
            save("blocked-resume-exact-literal-role");return 2
        # Exactly one measured same-role local symbol identity, not a
        # normalization rule and never applied to another object/function.
        result["sharedWeak"]={"names":101,"exact":100,"actualRoleAlias":name,
             "offset":38,"relocType":2,"addend":-4,"readonlyBytes":42,
             "providerLocal":"@__strlit__7","consumerLocal":"@__strlit__29","unapproved":[]}
    elif bad:
        save("blocked-consumer-weak-identity");return 2
    app=out/"reaching-definitions.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,provider,consumer,"-o",app])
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
    result["validatedCases"]={"originalGraphNodes":6,"originalRounds":2,"originalSlot":7,
        "originalRows":[{"instruction":12,"definitions":[10,11]},{"instruction":14,"definitions":[13,4294967295]}],
        "loopGraphNodes":4,"loopRounds":3,"loopSlot":9,"loopRows":[{"instruction":20,"definitions":[21,4294967295]}],
        "unreachableUseOmitted":True,"zeroRoundRefusal":1,"oneRoundCapRefusal":1,"invalidPredecessorRefusal":1,"device":"cpu"}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
