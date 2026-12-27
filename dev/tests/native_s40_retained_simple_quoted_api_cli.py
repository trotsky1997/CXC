#!/usr/bin/env python3
"""One ordinary Native consumer of four retained original quoted/lexical-state/CPU stage objects."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
def load(path):return json.loads(path.read_text())
quoted=r/"simple-quoted-runs-push-original-cp71"
state=r/"lexical-state-columns-original-cp66"
stages=r/"classify-original-cp62"
cpu=r/"native-lowir-liveness-provider-resume"
prior=load(quoted/"observation.json")
stateobs=load(state/"observation.json")
assert sdk.name.startswith("installed-g1-cp71-") or str(driver)==prior["argv"][0]
assert prior["scope"]=="ordinary-native-original-simple-quoted-runs" and prior["rc"]==0
assert prior["recordedInventorySourceBytes"]==3389 and prior["sourceBytes"]==3417
assert stateobs["scope"]=="ordinary-native-original-lexical-state-columns" and stateobs["rc"]==0
old=load(stages/"observation.json")
assert old["scope"]=="ordinary-native-original-classification-route" and old["rc"]==0
cpuobs=load(cpu/"observation.json")
assert cpuobs["scope"]=="actual-ordinary-native-cpu-liveness-provider-closure-continuation" and cpuobs["status"]=="providers-compiled"
assert all(cpuobs[k] is False for k in ("strict","gpu","link","target","fullNativeStrictSelfBootstrapAccepted"))
oldcpu=next(x for x in cpuobs["actions"] if x["name"]=="stages_cpu")
assert oldcpu["rc"]==0 and oldcpu["objectExists"] and oldcpu["objectBytes"]==114776
assert "--strict" not in oldcpu["argv"]
for val in (prior,stateobs,old):
    assert not val["strictClaim"] and val["linkActions"]==val["targetActions"]==0 and val["inventoryFlags"]==[]
historical=load(r/"native-lowir-liveness-retained-link-corrected/observation.json")
assert historical["status"]=="accepted" and not historical["strict"] and not historical["gpu"]
assert {x["name"]:x["rc"] for x in historical["actions"]}=={"consumer":0,"link":0,"target":42}
assert any(x["object"]==str(cpu/"stages_cpu.obj") for x in historical["retained"])
spec=(
    ("quoted",quoted,"actual","simple_quoted_runs.cpp",3417,46584,126,112,prior),
    ("state",state,"actual","lexical_state_columns.cpp",1519,58448,154,133,stateobs),
    ("stages",stages,"actual","stages.cpp",3143,46848,168,115,old),
    ("cpu",cpu,"stages_cpu","stages_cpu.cpp",5294,114776,350,258,oldcpu))
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
start=time.monotonic_ns()
def physical(obj,label,kind):
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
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
"sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp":{3490,4011,6759}}
observed={}
for k,rows in recorded.items():
    ns={n for n,path in rows.values()}
    if len(ns)>1:
        assert k in delta and ns==delta[k],(k,rows)
        observed[k]=rows
assert set(observed)==set(delta)
assert {x[0] for x in recorded["source:gpu_compile/stages.hpp"].values()}=={2320}
assert len(recorded["source:gpu_compile/stages.hpp"])==4
assert len(recorded["source:gpu_compile/lexical_state_columns.hpp"])==2
assert len({x[0] for x in recorded["source:gpu_compile/lexical_state_columns.hpp"].values()})==1
# Exact additive iterator differences across the actual physical SDKs.
ik="sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp"
iters={n:Path(path).read_bytes() for n,path in recorded[ik].values()}
def remove_insert(new,marker,ending,expected_bytes,lines):
    pos=new.index(marker);end=new.index(ending,pos)+len(ending)
    inserted=new[pos:end]
    assert len(inserted)==expected_bytes and inserted.count(b"\n")==lines
    return new[:pos]+new[end:]
without_distance=remove_insert(iters[6759],b"\n// Signed selected distance.",b"\n}\n\n",1459,31)
assert len(without_distance)==5300
without_prev=remove_insert(without_distance,b"\n// Genuine inverse movement on a copied iterator.",b"\n}\n\n",1289,26)
assert without_prev==iters[4011]
for graph in types.values():
    ids={e["id"] for e in graph["entities"] if e["kind"]=="function" and e["name"] in {"advance","next","prev","distance"}}
    assert not any(e["instantiated"] for e in graph["entities"] if e["id"] in ids)
    assert not any(x["directCall"] and x["entityId"] in ids for x in graph["expressions"])
movement_pattern=r"(_ZSt(4prev|4next|8distance)|_ZNSt.*(4prev|4next|8distance))"
assert all(not re.search(movement_pattern,(out/(k+"-symbols.txt")).read_text()) for k in providers)
for k,n in (("sdk:usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp",17302),
            ("sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/native_allocation_api.hpp",459)):
    assert {x[0] for x in recorded[k].values()}=={n} and len(recorded[k])==4
project_edges={
 ("quoted","stages","_ZN3cxc11gpu_compile17gpu_backend_builtEv"),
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
summary={"scope":"ordinary-native-retained-simple-quoted-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,
         "providers":providers,"classifiedHeaderDifferences":observed,
         "projectEdges":sorted(project_edges),"sharedWeakDefinitions":shared_weak,
         "pendingRuntimeSymbols":sorted(runtime),"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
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
src=root/"dev/tests/fixtures/native_simple_quoted_runs/main.cpp"
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and obj.stat().st_size==d["objectBytes"]
shared={}
for row in d["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),sdk)
    if k in recorded:
        ns={n for n,p in recorded[k].values()}
        assert row["bytes"] in ns,(k,row["bytes"],ns)
        shared[k]=row["bytes"]
    else:assert k is not None or path.resolve(strict=True)==src
assert shared["source:gpu_compile/simple_quoted_runs.hpp"]==recorded["source:gpu_compile/simple_quoted_runs.hpp"]["quoted"][0]
assert shared["source:gpu_compile/lexical_state_columns.hpp"]==recorded["source:gpu_compile/lexical_state_columns.hpp"]["state"][0]
assert shared["source:gpu_compile/stages.hpp"]==2320
im,sy,w,tls=physical(obj,"consumer",1)
assert not sy&strong_all
# Five actual physical user API call targets, typed definition + consumer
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
 "lexical_state_columns_cpu":("state","_ZN3cxc11gpu_compile25lexical_state_columns_cpuERKSsm"),
 "simple_quoted_runs_cpu":("quoted","_ZN3cxc11gpu_compile22simple_quoted_runs_cpuERKSsRKNS0_19LexicalStateColumnsE"),
 "simple_quoted_runs":("quoted","_ZN3cxc11gpu_compile18simple_quoted_runsERKSsRKNS0_19LexicalStateColumnsENS0_6DeviceE"),
 "collect_runs":("quoted","_ZN3cxc11gpu_compile20simple_quoted_detail12collect_runsERKSt6vectorIjSaIjEERNS0_16SimpleQuotedRunsE"),
 "validate_input":("quoted","_ZN3cxc11gpu_compile20simple_quoted_detail14validate_inputERKSsRKNS0_19LexicalStateColumnsERmRSs")}
calls={}
for name,(role,symbol) in api.items():
    assert symbol in im and symbol in exports[role] and symbol not in w
    pt=types[role];available={shape(pt,e["typeId"]) for e in pt["entities"] if e["kind"]=="function" and e["name"]==name and e["defined"]}
    ids={e["id"] for e in t["entities"] if e["kind"]=="function" and e["name"]==name and not e["defined"] and shape(t,e["typeId"]) in available}
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
    assert sites,(name,ids)
    calls[symbol]=len(sites)
assert {s for s in im if s.startswith("_ZN3cxc")}=={v[1] for v in api.values()}
ids={e["id"] for e in t["entities"] if e["kind"]=="function" and e["name"] in {"advance","next","prev","distance"}}
assert not any(e["instantiated"] for e in t["entities"] if e["id"] in ids)
assert not any(x["directCall"] and x["entityId"] in ids for x in t["expressions"])
assert not re.search(movement_pattern,(out/"consumer-symbols.txt").read_text())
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
summary.update({"groups":17,"growthRuns":64,"actualOwnerMappings":maps,"actualOwnerReleases":unmaps,
                "elapsedNs":time.monotonic_ns()-start});save();print(json.dumps(summary))
