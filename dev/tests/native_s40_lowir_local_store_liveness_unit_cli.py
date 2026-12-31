#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual original local-store-liveness unit and five retained current owners."""
import argparse,collections,itertools,json,os,re,struct,subprocess,time
from pathlib import Path
from native_s40_lowir_reaching_defs_unit_cli import elf,physical_weak

def symbols(path):
    defined=subprocess.check_output(["nm","-g","--defined-only",str(path)],text=True)
    undefined=subprocess.check_output(["nm","-u",str(path)],text=True)
    defs={x.split()[-1]:(x.split()[-2],x.split()[0]) for x in defined.splitlines() if x.split()}
    und=[x.split()[-1] for x in undefined.splitlines() if x.split()]
    return defs,und

def physical_identity(path):
    s=path.stat();return s.st_dev,s.st_ino,s.st_size

def dep_rows(path):
    d=json.loads(path.read_text())
    assert d["accepted"] and d["inputIdentities"]==len(d["inputs"])
    rows={v["path"]:(v["device"],v["inode"],v["bytes"]) for v in d["inputs"]}
    assert len(rows)==len(d["inputs"])
    assert all(physical_identity(Path(k))==v for k,v in rows.items())
    return d,rows

def exact_alias(left,right,name,offset,body_size,relocs,local_left,local_right):
    # Only this measured local-literal identity on the two actual retained
    # role pairs; no normalization for any other object or function.
    literal=b"selected vector capacity exceeds max_size"+bytes([0])
    def actual(path,expected):
        _,_,w,se,sec=elf(path);body,rel=w[name]
        if len(body)!=body_size or len(rel)!=relocs:return None
        sites=[r for r in rel if r[0]==offset]
        if len(sites)!=1:return None
        off,kind,target,add=sites[0];n,info,ndx,val,size=target
        if ((off,kind,add,n,info,ndx,val,size)!=(offset,2,-4,*expected) or
            se[ndx][1:3]!=(1,2) or sec(ndx)[val:val+size]!=literal):return None
        b,rows=physical_weak(path)[name]
        return b,tuple(r for r in rows if r[0]!=offset)
    a,b=actual(left,local_left),actual(right,local_right)
    return a is not None and a==b

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--retained-consumer",type=Path)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];stage=repo.parent
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver==(stage/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc").resolve(strict=True)
    unit=repo/"dev/tests/gpu_lowir_local_store_liveness_unit.cpp";assert unit.stat().st_size==3690
    spec={
      "store":("work/cp146-local-store-liveness-current-provider/receipts","production.obj",
          "production.dependencies.json",7096984,149480,91,393473,"dev/src/gpu_compile/lowir_local_store_liveness.cpp"),
      "decoder":("work/cp147-local-decoder-current-provider/receipts","production.obj",
          "production.dependencies.json",7097098,116328,84,338533,"dev/src/gpu_compile/lowir_local_facts.cpp"),
      "program":("work/cp148-program-current-provider/receipts","production.obj",
          "production.dependencies.json",7097139,352264,80,348849,"dev/src/lowir/program.cpp"),
      "name":("work/cp149-name-table-current-provider/receipts","production.obj",
          "production.dependencies.json",7097178,52160,54,189049,"dev/src/lowir/name_table.cpp"),
      "arena":("work/cp146-current-posttoken-leaves-native/arena/receipts/arena","actual.obj",
          "dependencies.json",7096894,4520,30,38122,"dev/src/support/memory/arena.cpp")}
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];report={"scope":"actual-current-cp144-native-local-store-liveness-unit","actions":actions,
        "strict":False,"gpu":False,"typedProofAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        report["status"]=status;(out/"observation.json").write_text(json.dumps(report,indent=2))
    def stop(status):
        save(status);print(json.dumps(report));return 2
    objs={};deps={};defs={};und={};ws={};report["retained"]={}
    for role,(directory,objname,depname,inode,size,inputs,inputbytes,source) in spec.items():
        folder=stage/directory;obj=folder/objname
        if physical_identity(obj)!=(35,inode,size):return stop("blocked-retained-object-identity")
        o=json.loads((folder/"observation.json").read_text())
        if o["rc"]!=0 or o["argv"][0]!=str(driver) or o["objectBytes"]!=size or str(repo/source) not in o["argv"]:
            return stop("blocked-retained-provenance")
        if role=="arena":
            if o["attempted"]!=1 or o["linkActions"] or o["targetActions"] or o["strictClaim"]:
                return stop("blocked-arena-provenance")
        elif o["status"]!="production-compiled" or o["strict"] or o["link"] or o["target"]:
            return stop("blocked-retained-provenance")
        d,r=dep_rows(folder/depname)
        if d["source"]!=str(repo/source) or d["objectBytes"]!=size or d["inputIdentities"]!=inputs or d["inputBytes"]!=inputbytes:
            return stop("blocked-retained-inputs")
        objs[role]=obj;deps[role]=r;defs[role],und[role]=symbols(obj);ws[role]=physical_weak(obj)
        report["retained"][role]={"path":str(obj),"device":35,"inode":inode,"objectBytes":size,
            "inputIdentities":inputs,"inputBytes":inputbytes,"namedImports":len(und[role])}
    expected_edges={
      ("store","_ZN3cxc11gpu_compile31collect_local_instruction_factsERKN5lowir7ProgramERKNS1_12FunctionBodyERKNS0_19LowirPointerOriginsE","decoder","0000000000000450"),
      ("decoder","_ZNK5lowir7Program13call_boundaryERKN11lowir_model11InstructionE","program","0000000000004540"),
      ("program","_ZN5lowir9NameTableC1ER5Arena","name","00000000000001a0"),
      ("program","_ZN5ArenaD1Ev","arena","0000000000000040"),
      ("name","_ZN5Arena13allocate_slowEmm","arena","0000000000000080")}
    edges=set();remaining=set()
    for role in objs:
        for name in und[role]:
            owners=[(r,defs[r][name]) for r in objs if name in defs[r]]
            if not owners:remaining.add(name);continue
            if len(owners)!=1 or owners[0][1][0]!="T":return stop("blocked-retained-ambiguous-edge")
            edges.add((role,name,owners[0][0],owners[0][1][1]))
    runtime=set(["_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev","_ZNSt12length_errorC1EPKc",
        "_ZNSt12length_errorD1Ev","_ZNSt13runtime_errorC1EPKcm","_ZNSt13runtime_errorD1Ev",
        "_ZNSt20bad_array_new_lengthD1Ev","_ZNSt9bad_allocD1Ev","_ZNSt9bad_allocD2Ev",
        "_ZNSt9exceptionD2Ev","_ZTISt12length_error","_ZTISt20bad_array_new_length","_ZTISt9bad_alloc",
        "_ZTVSt20bad_array_new_length","_ZTVSt9bad_alloc","_ZTVSt9exception","__cppgm_eh_catch",
        "__cppgm_eh_dispatch","__cppgm_eh_payload","__cppgm_eh_selector","__cppgm_eh_top",
        "__cxa_allocate_exception","__cxa_begin_catch","__cxa_end_catch","__cxa_rethrow","__cxa_throw",
        "cppgm_builtin_operator_delete","cppgm_builtin_operator_new","free","malloc","memcmp","memcpy",
        "memmove","memset","strcmp","strlen"])
    report["retainedEdges"]=sorted(edges);report["retainedRuntimeImports"]=sorted(remaining)
    if edges!=expected_edges or remaining!=runtime:return stop("blocked-retained-symbol-closure")
    pair_alias={
        ("store","program"):("_ZNKSt6vectorIjSaIjEE12check_appendEm",62,105,8,
            ("@__strlit__3",1,535,176,42),("@__strlit__40",1,1233,784,42)),
        ("program","name"):("_ZNKSt6vectorIjSaIjEE12check_lengthEm",38,77,7,
            ("@__strlit__40",1,1233,784,42),("@__strlit__2",1,206,5,42))}
    pc=wc=ec=0;report["retainedPairChecks"]=[]
    for left,right in itertools.combinations(objs,2):
        common=set(deps[left])&set(deps[right])
        if any(deps[left][v]!=deps[right][v] for v in common):return stop("blocked-retained-input-identity")
        pc+=len(common);shared=set(ws[left])&set(ws[right]);bad=sorted(n for n in shared if ws[left][n]!=ws[right][n])
        wc+=len(shared);ec+=len(shared)-len(bad)
        row={"pair":[left,right],"inputs":len(common),"weakNames":len(shared),"exact":len(shared)-len(bad),"aliases":[]}
        if (left,right) in pair_alias:
            alias=pair_alias[left,right]
            if bad!=[alias[0]] or not exact_alias(objs[left],objs[right],*alias):
                return stop("blocked-retained-exact-role-alias")
            row["aliases"]=[alias]
        elif bad:return stop("blocked-retained-weak-identity")
        report["retainedPairChecks"].append(row)
    if (pc,wc,ec)!=(511,483,481):return stop("blocked-retained-measured-coverage")
    report["retainedCoverage"]={"inputChecks":pc,"weakChecks":wc,"weakExact":ec,
        "roleAliases":2,"projectEdges":5,"runtimeImports":36};save("retained-preflight")
    def run(label,args,trace_calls="execve"):
        argv=list(map(str,args));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_calls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,
            capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");actual=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',actual)==[argv[0]]
        return q,actual
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    if a.retained_consumer:
        prior_dir=stage/"work/cp150-local-store-liveness-current-unit/receipts"
        assert a.retained_consumer.resolve(strict=True)==prior_dir
        consumer=prior_dir/"consumer.obj";dep=prior_dir/"consumer.dependencies.json"
        assert physical_identity(consumer)==(35,7097394,181848)
        assert physical_identity(dep)==(35,7097395,101520)
        prior=json.loads((prior_dir/"observation.json").read_text())
        assert prior["status"]=="blocked-consumer-runtime-scope" and prior["consumerUnresolved"]==["_ZN2cx6native14standard_errorEv"]
        assert prior["retainedCoverage"]==report["retainedCoverage"] and prior["retained"]==report["retained"]
        assert len(prior["actions"])==1 and prior["actions"][0]["rc"]==0
        row=prior["actions"][0]
        assert row["name"]=="consumer" and row["argv"][0]==str(driver) and str(unit) in row["argv"]
        assert row["sourceBytes"]==3690 and row["objectBytes"]==181848 and row["inputIdentities"]==87 and row["inputBytes"]==338977
        report["retainedConsumer"]=str(consumer);report["priorConsumerAction"]=row
    else:
        consumer=out/"consumer.obj";dep=out/"consumer.dependencies.json";diag=out/"consumer.diagnostics.json"
        q,_=run("consumer",[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-UNDEBUG","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",unit,"-o",consumer])
        if q.returncode:
            assert not consumer.exists();return stop("blocked-consumer")
    data=consumer.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    d,r=dep_rows(dep)
    assert d["source"]==str(unit) and d["objectBytes"]==len(data)
    if not a.retained_consumer:
        actions[-1].update(sourceBytes=unit.stat().st_size,objectBytes=len(data),
            inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    elif (d["inputIdentities"],d["inputBytes"])!=(87,338977):
        return stop("blocked-retained-consumer-inputs")
    imports=subprocess.check_output(["nm","-u",str(consumer)],text=True);(out/"consumer.imports.txt").write_text(imports)
    cd,cu=symbols(consumer);pool=set().union(*(set(x) for x in defs.values()))
    actual=[n for n in cu if n in pool]
    # Resolve actual physical demand from retained store export, not a
    # guessed mangled spelling or accepted runtime/project category.
    required="cxc::gpu_compile::observe_local_store_liveness(cxc::gpu_compile::LowirPointerOrigins const&, cxc::gpu_compile::LocalInstructionFacts const&, std::vector<cxc::gpu_compile::LocalStoreBlockOrder, std::allocator<cxc::gpu_compile::LocalStoreBlockOrder> > const&)"
    actual_demangled=subprocess.check_output(["c++filt",*actual],text=True).splitlines() if actual else []
    report["consumerProjectImports"]=actual
    if actual_demangled!=[required] or defs["store"].get(actual[0],("",))[0]!="T":
        return stop("blocked-consumer-project-closure")
    # Four exact output helpers were physically seen and linked on the
    # current CP145 assertion-enabled unit, not a general SDK allowlist.
    prior=stage/"work/cp145-reaching-definitions-current-consumer/receipts/consumer.obj"
    _,prior_u=symbols(prior)
    output_roles={"_ZN2cx6native11output_textERNS0_12OutputStreamEPKc",
        "_ZN2cx6native12output_flushERNS0_12OutputStreamE","_ZN2cx6native12output_writeERNS0_12OutputStreamEPKcm",
        "_ZN2cx6native23output_unsigned_decimalERNS0_12OutputStreamEy"}
    if not output_roles<=set(prior_u):return stop("blocked-known-output-roles")
    extra=sorted(set(cu)-pool-runtime-output_roles);report["consumerUnresolved"]=extra
    if a.retained_consumer:
        # Exact actual selected archive identity and one demanded runtime
        # symbol. No general exported-symbol allowance.
        stderr_role="_ZN2cx6native14standard_errorEv"
        archive=sdk/"sysroot/usr/lib/cxc/freestanding-output/libcxrt-output.a"
        if extra!=[stderr_role] or physical_identity(archive)!=(35,7096234,6262):
            return stop("blocked-retained-runtime-identity")
        members=subprocess.check_output(["ar","t",str(archive)],text=True).splitlines()
        named=subprocess.check_output(["nm","-g","--defined-only",str(archive)],text=True)
        selected=[x for x in named.splitlines() if x.split()[-1:]==[stderr_role]]
        if members!=["output.obj"] or selected!=["0000000000000410 T "+stderr_role]:
            return stop("blocked-retained-output-role")
        report["exactAdditionalRuntimeImport"]={"name":stderr_role,"archive":str(archive),
            "member":"output.obj","offset":1040,"device":35,"inode":7096234,"bytes":6262}
        report["consumerUnresolved"]=[]
    elif extra:return stop("blocked-consumer-runtime-scope")
    cw=physical_weak(consumer);report["consumerPairChecks"]=[]
    c_local=("@__strlit__22",1,607,802,42)
    consumer_aliases={
        "decoder":[("_ZNKSt6vectorIN3cxc11gpu_compile15LocalCallEffectESaIS2_EE12check_appendEm",62,105,8,
             ("@__strlit__3",1,451,176,42),c_local),
            ("_ZNKSt6vectorIN3cxc11gpu_compile17LocalReturnEscapeESaIS2_EE12check_appendEm",62,105,8,
             ("@__strlit__3",1,451,176,42),c_local)],
        "program":[("_ZNKSt6vectorIjSaIjEE12check_lengthEm",38,77,7,
             ("@__strlit__40",1,1233,784,42),c_local)],
        "name":[("_ZNKSt6vectorIjSaIjEE12check_lengthEm",38,77,7,
             ("@__strlit__2",1,206,5,42),c_local)]}
    pci=wci=eci=0
    for role in objs:
        common=set(r)&set(deps[role])
        if any(r[v]!=deps[role][v] for v in common):return stop("blocked-consumer-input-identity")
        shared=set(cw)&set(ws[role]);bad=sorted(n for n in shared if cw[n]!=ws[role][n])
        pci+=len(common);wci+=len(shared);eci+=len(shared)-len(bad)
        row={"role":role,"inputs":len(common),"weakNames":len(shared),"exact":len(shared)-len(bad),"unapproved":bad}
        if a.retained_consumer:
            aliases=consumer_aliases.get(role,[])
            if bad!=sorted(x[0] for x in aliases) or not all(exact_alias(objs[role],consumer,*x) for x in aliases):
                return stop("blocked-retained-consumer-exact-role-alias")
            row["aliases"]=aliases;row["unapproved"]=[]
        report["consumerPairChecks"].append(row)
    if any(row["unapproved"] for row in report["consumerPairChecks"]):
        return stop("blocked-consumer-new-weak-identity")
    if a.retained_consumer and (pci,wci,eci)!=(324,443,439):
        return stop("blocked-retained-consumer-measured-coverage")
    app=out/"local-store-liveness.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*objs.values(),consumer,"-o",app])
    if q.returncode:return stop("blocked-link")
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    report["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode!=0:return stop("blocked-target")
    maps=collections.Counter();unmaps=collections.Counter()
    for line in trace.splitlines():
        if "mmap(" in line:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",line);assert m,line
            maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in line:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",line);assert m,line
            unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    report["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0}
    report["validatedCases"]=["consecutive-stores","read-and-call-barriers","width-identity-and-bounds",
        "ambiguous-origin","block-and-escape-boundaries"]
    save("accepted");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
