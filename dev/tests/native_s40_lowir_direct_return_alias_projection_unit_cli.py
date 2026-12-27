#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual bounded direct-return projection unit and two retained current owners."""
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

def dep_rows(path,repo,role):
    d=json.loads(path.read_text())
    assert d["accepted"]
    rows={v["path"]:(v["device"],v["inode"],v["bytes"]) for v in d["inputs"]}
    assert len(rows)==len(d["inputs"]) and all(physical_identity(Path(k))==v for k,v in rows.items())
    g=collections.defaultdict(list)
    for k,v in rows.items():g[v].append(k)
    assert len(g)==d["inputIdentities"] and sum(v[2] for v in g)==d["inputBytes"]
    duplicates={v for v,k in g.items() if len(k)>1}
    known=(35,6556468,19068)
    known_paths={str(repo/"dev/src/gpu_compile/../lowir/program.h"),str(repo/"dev/src/lowir/program.h")}
    if role=="alias":
        assert (d["inputIdentities"],len(rows),d["inputBytes"])==(86,87,350640)
        assert physical_identity(path)==(35,7098531,100373)
        assert duplicates=={known} and set(g[known])==known_paths
    elif role=="graph":
        assert not duplicates and len(rows)==88
        assert physical_identity(path)==(35,7099125,110002)
    elif duplicates:
        # The exact same Program header aliases were observed on the actual
        # CP158 provider; no other path or physical alias accepted.
        assert duplicates=={known} and set(g[known])==known_paths
    if duplicates:assert all(Path(k).resolve()==repo/"dev/src/lowir/program.h" for k in known_paths)
    return d,rows

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    repo=Path(__file__).resolve().parents[2];stage=repo.parent
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver==(stage/"installed-g1-cp144-grouped-final-admission-runtime/bin/cxc").resolve(strict=True)
    unit=repo/"dev/tests/gpu_lowir_direct_return_alias_unit.cpp";assert unit.stat().st_size==8124
    spec={
      "alias":("work/cp158-direct-return-alias-default-current-provider/receipts","production.obj",
          "production.dependencies.json",7098530,94728,86,350640,"dev/src/gpu_compile/lowir_direct_return_alias.cpp"),
      "graph":("work/cp161-call-graph-known-index-current-provider/receipts","production.obj",
          "production.dependencies.json",7099124,218736,88,398337,"dev/src/gpu_compile/lowir_call_graph.cpp")}
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];report={"scope":"actual-current-cp144-native-direct-return-projection-unit","actions":actions,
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
        if o["status"]!="production-compiled" or o["strict"] or o["link"] or o["target"]:
            return stop("blocked-retained-provenance")
        d,r=dep_rows(folder/depname,repo,role)
        if d["source"]!=str(repo/source) or d["objectBytes"]!=size or d["inputIdentities"]!=inputs or d["inputBytes"]!=inputbytes:
            return stop("blocked-retained-inputs")
        objs[role]=obj;deps[role]=r;defs[role],und[role]=symbols(obj);ws[role]=physical_weak(obj)
        report["retained"][role]={"path":str(obj),"device":35,"inode":inode,"objectBytes":size,
            "inputIdentities":inputs,"inputBytes":inputbytes,"namedImports":len(und[role])}
    expected_edges={
      ("alias","_ZN3cxc11gpu_compile22build_lowir_call_graphERKN5lowir7ProgramE","graph","0000000000000780")}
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
        "cppgm_builtin_operator_delete","cppgm_builtin_operator_new","free","malloc","memcpy",
        "memmove","memset","strlen"])
    report["retainedEdges"]=sorted(edges);report["retainedRuntimeImports"]=sorted(remaining)
    if edges!=expected_edges or remaining!=runtime:return stop("blocked-retained-symbol-closure")
    common=set(deps["alias"])&set(deps["graph"])
    if any(deps["alias"][v]!=deps["graph"][v] for v in common):return stop("blocked-retained-input-identity")
    shared=set(ws["alias"])&set(ws["graph"]);bad=sorted(n for n in shared if ws["alias"][n]!=ws["graph"][n])
    if len(common)!=80 or len(shared)!=94 or bad:return stop("blocked-retained-weak-identity")
    report["retainedCoverage"]={"inputChecks":80,"weakChecks":94,"weakExact":94,
        "projectEdges":1,"runtimeImports":len(runtime)};save("retained-preflight")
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
    consumer=out/"consumer.obj";dep=out/"consumer.dependencies.json";diag=out/"consumer.diagnostics.json"
    q,_=run("consumer",[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-UNDEBUG","-DCXC_NATIVE_DIRECT_RETURN_PROJECTION_ONLY=1","-I",repo/"dev/src",
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",unit,"-o",consumer])
    if q.returncode:
        assert not consumer.exists();return stop("blocked-consumer")
    data=consumer.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",data,16)==(1,62)
    d,r=dep_rows(dep,repo,"consumer")
    assert d["source"]==str(unit) and d["objectBytes"]==len(data)
    actions[-1].update(sourceBytes=unit.stat().st_size,objectBytes=len(data),
        inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    imports=subprocess.check_output(["nm","-uC",str(consumer)],text=True)
    (out/"consumer.imports.txt").write_text(imports)
    cd,cu=symbols(consumer);pool=set().union(*(set(x) for x in defs.values()))
    actual={n for n in cu if n in pool}
    required="cxc::gpu_compile::project_lowir_direct_return_aliases(cxc::gpu_compile::LowirCallGraph const&, cxc::gpu_compile::LowirCallArgumentOrigins const&, std::vector<cxc::gpu_compile::LowirFunctionReturnPointerOrigins, std::allocator<cxc::gpu_compile::LowirFunctionReturnPointerOrigins> > const&)"
    named=subprocess.check_output(["nm","-gC","--defined-only",str(objs["alias"])],text=True)
    assert [v for v in named.splitlines() if v.endswith(" T "+required)]==["00000000000001b0 T "+required]
    actual_demangled=subprocess.check_output(["c++filt",*sorted(actual)],text=True).splitlines() if actual else []
    if actual_demangled!=[required]:return stop("blocked-consumer-project-closure")
    expected={next(iter(actual)):("alias","00000000000001b0")}
    report["consumerProjectImports"]=sorted(actual)
    if actual!=set(expected):return stop("blocked-consumer-project-closure")
    for n,(role,addr) in expected.items():
        if [(k,defs[k][n]) for k in objs if n in defs[k]]!=[(role,("T",addr))]:
            return stop("blocked-consumer-project-owner")
    # Exact actual prior linked assertion/runtime roles only; never accept a
    # new external name merely because it resides in a known namespace.
    earlier=stage/"work/cp150-local-store-liveness-current-resume/receipts/observation.json"
    proof=json.loads(earlier.read_text())
    assert proof["status"]=="accepted" and proof["actions"][0]["rc"]==proof["actions"][1]["rc"]==0
    earlier_consumer=stage/"work/cp150-local-store-liveness-current-unit/receipts/consumer.obj"
    assert physical_identity(earlier_consumer)==(35,7097394,181848)
    current_runtime=set(proof["retainedRuntimeImports"])|set(symbols(earlier_consumer)[1])
    current_runtime-=set(proof["consumerProjectImports"])
    extra=sorted(set(cu)-actual-runtime-current_runtime);report["consumerUnresolved"]=extra
    if extra:return stop("blocked-consumer-runtime-scope")
    # Resolve just the necessary callgraph header role by physical file
    # identity; the original unit includes ../src, and all actual common
    # dependency path rows still must match exactly.
    required_header=repo/"dev/src/gpu_compile/lowir_direct_return_alias.hpp"
    key=str(required_header)
    required_identity=physical_identity(required_header)
    if deps["alias"].get(key)!=required_identity or not any(Path(k).resolve()==required_header and v==required_identity for k,v in r.items()):
        return stop("blocked-consumer-required-header")
    cw=physical_weak(consumer);report["consumerPairChecks"]=[]
    pci=wci=eci=0
    for role in objs:
        common=set(r)&set(deps[role])
        if any(r[v]!=deps[role][v] for v in common):return stop("blocked-consumer-input-identity")
        shared=set(cw)&set(ws[role]);bad=sorted(n for n in shared if cw[n]!=ws[role][n])
        pci+=len(common);wci+=len(shared);eci+=len(shared)-len(bad)
        row={"role":role,"inputs":len(common),"weakNames":len(shared),"exact":len(shared)-len(bad),"unapproved":bad}
        report["consumerPairChecks"].append(row)
    report["consumerCoverage"]={"inputs":pci,"weakChecks":wci,"weakExact":eci}
    if any(row["unapproved"] for row in report["consumerPairChecks"]):return stop("blocked-consumer-new-weak-identity")
    app=out/"direct-return-projection.app";facts=out/"link.json"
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
    report["validatedCases"]={"scope":"pure-direct-projection","existingProjectionCases":3,
        "defaultMissingDuplicateEmptySentinels":True,"fullProgramWrapperExecuted":False}
    save("accepted");print(json.dumps(report));return 0
if __name__=="__main__":raise SystemExit(main())
