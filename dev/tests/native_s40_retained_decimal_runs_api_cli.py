#!/usr/bin/env python3
"""One ordinary Native consumer of three retained original decimal/CPU stage objects."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--retained-consumer",action="store_true")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
def load(path):return json.loads(path.read_text())
decimal=r/"physical-decimal-runs-push-original-cp68"
stages=r/"classify-original-cp62"
cpu=r/"native-lowir-liveness-provider-resume"
prior=load(decimal/"observation.json")
assert sdk.name.startswith("installed-g1-cp68-") or str(driver)==prior["argv"][0]
if a.retained_consumer:
    assert sdk.name=="installed-g1-cp68-expected-primary-origin-prev-runtime"
assert prior["scope"]=="ordinary-native-original-physical-decimal-runs" and prior["rc"]==0
assert prior["recordedInventorySourceBytes"]==3308 and prior["sourceBytes"]==3342
old=load(stages/"observation.json")
assert old["scope"]=="ordinary-native-original-classification-route" and old["rc"]==0
cpuobs=load(cpu/"observation.json")
assert cpuobs["scope"]=="actual-ordinary-native-cpu-liveness-provider-closure-continuation" and cpuobs["status"]=="providers-compiled"
assert all(cpuobs[k] is False for k in ("strict","gpu","link","target","fullNativeStrictSelfBootstrapAccepted"))
oldcpu=next(x for x in cpuobs["actions"] if x["name"]=="stages_cpu")
assert oldcpu["rc"]==0 and oldcpu["objectExists"] and oldcpu["objectBytes"]==114776
assert "--strict" not in oldcpu["argv"]
for val in (prior,old):
    assert not val["strictClaim"] and val["linkActions"]==val["targetActions"]==0 and val["inventoryFlags"]==[]
historical=load(r/"native-lowir-liveness-retained-link-corrected/observation.json")
assert historical["status"]=="accepted" and not historical["strict"] and not historical["gpu"]
assert {x["name"]:x["rc"] for x in historical["actions"]}=={"consumer":0,"link":0,"target":42}
assert any(x["object"]==str(cpu/"stages_cpu.obj") for x in historical["retained"])
spec=(
    ("decimal",decimal,"actual","physical_decimal_runs.cpp",3342,43496,134,103,prior),
    ("stages",stages,"actual","stages.cpp",3143,46848,168,115,old),
    ("cpu",cpu,"stages_cpu","stages_cpu.cpp",5294,114776,350,258,oldcpu))
out=a.directory.resolve()
if a.retained_consumer:
    assert out==r/"retained-decimal-api-schema-cp69"
    past=load(out/"observation.json")
    assert (out/"consumer.obj").stat().st_size==63240
    assert set(past["actions"])=={"consumer"} and past["actions"]["consumer"]["rc"]==0
    assert past["actions"]["consumer"]["elapsedNs"]==2410948480
    assert not (out/"witness.app").exists() and not (out/"link.json").exists()
else:
    past=None;out.mkdir(parents=True,exist_ok=False)
start=time.monotonic_ns()
def physical(obj,label,kind):
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    report=out/(label+"-symbols.txt")
    if a.retained_consumer and label in ("decimal","stages","cpu"):
        raw=report.read_text()
        assert raw
    else:
        raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
        report.write_text(raw)
    im=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
    strong=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    weak=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+WEAK\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    tls=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    if kind==1 and "__cppgm_eh_top" in im:
        assert tls and set(tls)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
    return im,strong,weak,len(tls)
def identity(path,row):
    st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def key(path,producer_sdk):
    if path.is_relative_to(root/"dev/src"):return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(producer_sdk/"sysroot"):return "sdk:"+str(path.relative_to(producer_sdk/"sysroot"))
    return None
recorded=collections.defaultdict(dict);providers={};types={};imports={};exports={};weaks={}
for name,loc,stem,source,nbytes,obytes,ntls,nweak,obs in spec:
    src=root/"dev/src/gpu_compile"/source
    assert src.stat().st_size==nbytes
    obj=loc/(stem+".obj")
    dep=load(loc/("dependencies.json" if stem=="actual" else stem+".dependencies.json"))
    g=load(loc/("diagnostics.json" if stem=="actual" else stem+".diagnostics.json"))
    assert dep["accepted"] and dep["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert Path(dep["source"])==src and Path(dep["object"])==obj and dep["objectBytes"]==obj.stat().st_size==obytes
    argv=obs["argv"];producer_sdk=Path(argv[0]).resolve(strict=True).parent.parent
    assert all(x in argv for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
        "--sysroot="+str(producer_sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-c",str(src)))
    for row in dep["inputs"]:
        path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),producer_sdk)
        assert k is not None
        recorded[k][name]=(row["bytes"],str(path))
    if stem=="actual":
        t=load(loc/"typed.json");assert t["accepted"] and t["safety"]=="ordinary-native";types[name]=t
    im,sy,w,tls=physical(obj,name,1)
    assert tls==ntls and len(w)==nweak
    if stem=="actual":assert im==set(obs["namedPhysicalImports"])
    assert not sy&set().union(*exports.values())
    imports[name]=im;exports[name]=sy;weaks[name]=w
    providers[name]={"object":str(obj),"objectBytes":obytes,"source":str(src),"sourceBytes":nbytes,
                     "compiler":argv[0],"typedFactsRetained":name in types,
                     "namedImports":sorted(im),"strongExports":sorted(sy),"weakExports":sorted(w),"ehTpoff32":tls}
# Exact observed shared-header differences, not a universal ABI compatibility rule.
# Prior source review: these extent changes are new memchr/strtold declarations,
# extracted unchanged traits/declval, appended packed bool specialization (unused
# by the CPU stages), and new output_iterator_tag/next (unused by stages).
delta={
"sdk:usr/include/cstring":{270,286},
"sdk:usr/include/string.h":{849,1515},
"sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/float_parse.hpp":{680,882},
"sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp":{1666,1823},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/type_traits_core.hpp":{665,2302},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/utility_core.hpp":{1047,1211},
"sdk:usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp":{21803,21953},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp":{3490,4011}}
observed={}
for k,rows in recorded.items():
    ns={n for n,path in rows.values()}
    if len(ns)>1:
        assert k in delta and ns==delta[k],(k,rows)
        observed[k]=rows
assert set(observed)==set(delta)
assert {x[0] for x in recorded["source:gpu_compile/stages.hpp"].values()}=={2320}
assert len(recorded["source:gpu_compile/stages.hpp"])==3
for k,n in (("sdk:usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp",17302),
            ("sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/native_allocation_api.hpp",459)):
    assert {x[0] for x in recorded[k].values()}=={n} and len(recorded[k])==3
project_edges={
 ("decimal","stages","_ZN3cxc11gpu_compile17gpu_backend_builtEv"),
 ("stages","cpu","_ZN3cxc11gpu_compile12classify_cpuERKSs"),
 ("stages","cpu","_ZN3cxc11gpu_compile8flow_cpuERKNS0_9FlowGraphEj"),
 ("cpu","stages","_ZN3cxc11gpu_compile11valid_graphERKNS0_9FlowGraphERSs")}
actual_edges={(f,to,s) for f,im in imports.items() for s in im if s.startswith("_ZN3cxc")
                 for to,sy in exports.items() if s in sy}
assert actual_edges==project_edges
assert set().union(*(set(s for s in im if s.startswith("_ZN3cxc")) for im in imports.values()))=={s for _,_,s in project_edges}
assert not ({s for _,_,s in project_edges}&set().union(*weaks.values()))
shared_weak={s:sorted(k for k,w in weaks.items() if s in w)
             for s in set().union(*weaks.values()) if sum(s in w for w in weaks.values())>1}
strong_all=set().union(*exports.values())
runtime=set().union(*imports.values())-strong_all
expected_runtime={"_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev","_ZNSt12length_errorC1EPKc",
"_ZNSt12length_errorD1Ev","_ZNSt9bad_allocD1Ev","_ZNSt9exceptionD2Ev","_ZTISt12length_error","_ZTISt9bad_alloc",
"_ZTVSt9bad_alloc","_ZTVSt9exception","__cppgm_eh_catch","__cppgm_eh_dispatch","__cppgm_eh_payload",
"__cppgm_eh_selector","__cppgm_eh_top","__cxa_allocate_exception","__cxa_begin_catch","__cxa_end_catch",
"__cxa_rethrow","__cxa_throw","free","malloc","memcpy","memmove","memset","strlen"}
assert runtime==expected_runtime,(runtime-expected_runtime,expected_runtime-runtime)
summary={"scope":"ordinary-native-retained-physical-decimal-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,
         "providers":providers,"classifiedHeaderDifferences":observed,
         "projectEdges":sorted(project_edges),"sharedWeakDefinitions":shared_weak,
         "pendingRuntimeSymbols":sorted(runtime),"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
if a.retained_consumer:
    assert {k:v for k,v in past.items() if k!="actions"}==json.loads(json.dumps({k:v for k,v in summary.items() if k!="actions"}))
    summary["actions"]=past["actions"]
    summary["retainedConsumerCompile"]=True
    summary["retainedConsumerSourceReceipt"]=str(out)
else:
    save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
def run(label,argv,rc,events="execve,execveat,connect"):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");start=time.monotonic_ns()
    q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
    summary["actions"][label]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start};save()
    assert q.returncode==rc,(label,q.returncode,q.stderr)
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
    assert "execveat(" not in raw and "connect(" not in raw
    return q,raw
src=root/"dev/tests/fixtures/native_physical_decimal_runs/main.cpp"
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
compile_argv=[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
              "--diagnostic-facts="+str(diag),"-c",src,"-o",obj]
if a.retained_consumer:
    assert past["actions"]["consumer"]["argv"]==list(map(os.fspath,compile_argv))
    trace=(out/"consumer.trace").read_text()
    assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)] and "execveat(" not in trace and "connect(" not in trace
else:
    run("consumer",compile_argv,0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and obj.stat().st_size==d["objectBytes"]
shared={}
for row in d["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),sdk)
    if k in recorded:
        ns={n for n,p in recorded[k].values()}
        if row["bytes"] not in ns:
            assert a.retained_consumer and k=="sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp"
            assert ns=={3490,4011} and row["bytes"]==5300
            original=Path(next(p for n,p in recorded[k].values() if n==4011)).read_bytes()
            current=path.read_bytes()
            insertion_marker=b"\n// Genuine inverse movement on a copied iterator."
            assert current.count(insertion_marker)==1
            pos=current.index(insertion_marker)
            end=current.index(b"\n}\n\n",pos)+len(b"\n}\n\n")
            added=current[pos:end]
            assert len(added)==1289 and current[:pos]+current[end:]==original
            assert added.count(b"\n")==26 and b"constexpr Iterator prev(" in added
            assert b"position-=count;" in added and b"while(count<0){++position;++count;}" in added
            names={"prev","next","advance"}
            for graph in (t,types["decimal"],types["stages"]):
                relevant={e["id"] for e in graph["entities"] if e["kind"]=="function" and e["name"] in names}
                assert not any(e["instantiated"] for e in graph["entities"] if e["id"] in relevant)
                assert not any(x["directCall"] and x["entityId"] in relevant for x in graph["expressions"])
            summary["consumerIteratorDelta"]={"recordedOldExtents":sorted(ns),"actualCurrentExtent":5300,
                "exactInsertedBytes":len(added),"exactAddedLines":26,"noExistingBytesChanged":True,
                "actualTypedMovementInstantiations":0,"actualTypedMovementDirectCalls":0}
        shared[k]=row["bytes"]
    else:assert k is not None or path.resolve(strict=True)==src
assert shared["source:gpu_compile/physical_decimal_runs.hpp"]==recorded["source:gpu_compile/physical_decimal_runs.hpp"]["decimal"][0]
assert shared["source:gpu_compile/stages.hpp"]==2320
im,sy,w,tls=physical(obj,"consumer",1)
assert not sy&strong_all
if a.retained_consumer:
    assert "consumerIteratorDelta" in summary
    pattern=r"(_ZSt(4prev|4next)|_ZNSt.*(4prev|4next))"
    assert all(not re.search(pattern,(out/(k+"-symbols.txt")).read_text()) for k in ("decimal","stages","cpu","consumer"))
    summary["consumerIteratorDelta"]["actualPhysicalPrevNextSymbols"]=0
# Four actual physical user API call targets, typed definition + consumer
# declaration/signature shape and real direct call sites. Stage CPU's historical
# receipt has no typed facts; only its exact physical project edge is claimed.
def shape(graph,tid):
    by_id={x["id"]:x for x in graph["types"]}
    def rec(i):
        if i is None:return None
        x=by_id[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                           tuple(rec(p) for p in x["parameterTypeIds"]))
    return rec(tid)
api={
 "physical_decimal_runs_cpu":"_ZN3cxc11gpu_compile25physical_decimal_runs_cpuERKSs",
 "physical_decimal_runs":"_ZN3cxc11gpu_compile21physical_decimal_runsERKSsNS0_6DeviceE",
 "collect_runs":"_ZN3cxc11gpu_compile23physical_decimal_detail12collect_runsERKSt6vectorIhSaIhEERNS0_19PhysicalDecimalRunsE",
 "valid_source_size":"_ZN3cxc11gpu_compile23physical_decimal_detail17valid_source_sizeEm"}
calls={}
for name,symbol in api.items():
    assert symbol in im and symbol in exports["decimal"] and symbol not in w
    pt=types["decimal"];available={shape(pt,e["typeId"]) for e in pt["entities"] if e["kind"]=="function" and e["name"]==name and e["defined"]}
    ids={e["id"] for e in t["entities"] if e["kind"]=="function" and e["name"]==name and not e["defined"] and shape(t,e["typeId"]) in available}
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
    assert sites,(name,ids)
    calls[symbol]=len(sites)
assert {s for s in im if s.startswith("_ZN3cxc")}==set(api.values())
summary.update({"consumerBytes":obj.stat().st_size,"consumerEhTpoff32":tls,"consumerSharedHeaders":shared,
                "apiTypedCallSites":calls,"typedWork":t["work"],
                "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,obj,*(Path(v["object"]) for v in providers.values()),"--linker=cxclinker","--link-facts",lh,"-o",app],0)
proof=load(lh)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkRoot"]==str(sdk)
assert not physical(app,"final-image",2)[0]
summary.update({"linkProof":proof,"imageBytes":app.stat().st_size});save()
q,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert q.stdout==q.stderr==b""
maps=re.findall(r"\bmmap\(NULL, (\d+), [^\n]*MAP_ANONYMOUS[^\n]*\) = (0x[0-9a-f]+)",raw)
unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+=\s+0",raw)
assert maps and collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps),(maps,unmaps)
summary.update({"groups":12,"growthRuns":64,"actualOwnerMappings":maps,"actualOwnerReleases":unmaps,
                "elapsedNs":time.monotonic_ns()-start});save();print(json.dumps(summary))
