#!/usr/bin/env python3
"""Ordinary Native consumer of one retained genuine original IdentifierRunLookup."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--retained-consumer",action="store_true")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
def load(path):return json.loads(path.read_text())
prior=r/"identifier-run-lookup-utility-cp74";o=load(prior/"observation.json")
assert sdk.name.startswith("installed-g1-cp74-") or str(driver)==o["argv"][0]
if a.retained_consumer:assert sdk.name=="installed-g1-cp74-caller-empty-aggregate-trait-runtime"
assert o["scope"]=="ordinary-native-original-identifier-run-lookup" and o["rc"]==0
assert not o["strictClaim"] and o["linkActions"]==o["targetActions"]==0
assert o["sourceBytes"]==3854 and o["recordedInventorySourceBytes"]==3834 and o["inventoryFlags"]==[]
prod=root/"dev/src/gpu_compile/native_identifier_run_lookup.cpp";assert prod.stat().st_size==3854
obj=prior/"actual.obj";assert obj.stat().st_size==o["objectBytes"]==32912
old=Path(o["argv"][0]).resolve(strict=True).parent.parent
pt=load(prior/"typed.json");pd=load(prior/"dependencies.json");pg=load(prior/"diagnostics.json")
assert pt["accepted"] and pt["safety"]=="ordinary-native" and pd["accepted"] and pd["complete"]
assert Path(pd["source"])==prod and Path(pd["object"])==obj and pd["objectBytes"]==32912
assert pg["accepted"] and pg["complete"] and pg["diagnosticCount"]==0
assert all(x in o["argv"] for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(old/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-c",str(prod)))
constructor="_ZN3cxc11gpu_compile25NativeIdentifierRunLookupC1ESsNS0_14IdentifierRunsE"
find="_ZNK3cxc11gpu_compile25NativeIdentifierRunLookup4findEmRSt17basic_string_viewIcSt11char_traitsIcEE"
api={"<constructor>":constructor,"find":find}
assert o["actualExports"]==api
out=a.directory.resolve();started=time.monotonic_ns()
if a.retained_consumer:
    assert out==r/"retained-identifier-lookup-api-cp75"
    past=load(out/"observation.json")
    assert (out/"consumer.obj").stat().st_size==74816
    assert set(past["actions"])=={"consumer"} and past["actions"]["consumer"]["rc"]==0
    assert past["actions"]["consumer"]["elapsedNs"]==2478220010
    assert not (out/"link.json").exists() and not (out/"witness.app").exists()
else:
    past=None;out.mkdir(parents=True,exist_ok=False)
def physical(path,label,kind):
    with path.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    report=out/(label+"-symbols.txt")
    if a.retained_consumer and label in ("lookup","consumer"):
        raw=report.read_text();assert raw
    else:
        raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",path],check=True,capture_output=True,text=True).stdout
        report.write_text(raw)
    im=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
    sy=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    w=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+WEAK\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    tls=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    if kind==1 and "__cppgm_eh_top" in im:
        assert tls and set(tls)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
    return im,sy,w,len(tls),raw
def identity(path,row):
    st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def key(path,sdkroot):
    if path.is_relative_to(root/"dev/src"):return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(sdkroot/"sysroot"):return "sdk:"+str(path.relative_to(sdkroot/"sysroot"))
    return None
recorded={}
for row in pd["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),old)
    assert k is not None
    recorded[k]=(row["bytes"],str(path))
im,sy,w,tls,raw=physical(obj,"lookup",1)
assert set(api.values())<=sy and not set(api.values())&w
assert im==set(o["namedPhysicalImports"]) and tls==90 and not any(x.startswith(("_ZN3cxc","_ZNK3cxc")) for x in im)
summary={"scope":"ordinary-native-retained-identifier-lookup-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,
         "provider":{"source":str(prod),"sourceBytes":3854,"object":str(obj),"objectBytes":32912,
                     "compiler":o["argv"][0],"namedImports":sorted(im),"strongExports":sorted(sy),
                     "weakExports":sorted(w),"ehTpoff32":tls},"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
if a.retained_consumer:
    assert {k:v for k,v in past.items() if k!="actions"}==json.loads(json.dumps({k:v for k,v in summary.items() if k!="actions"}))
    summary["actions"]=past["actions"];summary["retainedConsumerCompile"]=True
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
src=root/"dev/tests/fixtures/native_identifier_lookup_api/main.cpp";consumer=out/"consumer.obj"
typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
compile_argv=[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
              "--diagnostic-facts="+str(diag),"-c",src,"-o",consumer]
if a.retained_consumer:
    assert past["actions"]["consumer"]["argv"]==list(map(os.fspath,compile_argv))
    trace=(out/"consumer.trace").read_text()
    assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)] and "execveat(" not in trace and "connect(" not in trace
else:
    run("consumer",compile_argv,0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and consumer.stat().st_size==d["objectBytes"]
shared={}
for row in d["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),sdk)
    if k in recorded:
        assert row["bytes"]==recorded[k][0],(k,row["bytes"],recorded[k])
        shared[k]=row["bytes"]
    else:assert k is not None or path.resolve(strict=True)==src
for h in ("native_identifier_run_lookup.hpp","identifier_runs.hpp","stages.hpp"):
    assert shared["source:gpu_compile/"+h]==recorded["source:gpu_compile/"+h][0]
ci,cs,cw,ctls,craw=physical(consumer,"consumer",1)
assert not cs&sy and not set(api.values())&cw
assert {x for x in ci if x.startswith(("_ZN3cxc","_ZNK3cxc"))}==set(api.values())
def shape(graph,tid):
    by_id={x["id"]:x for x in graph["types"]}
    def rec(i):
        if i is None:return None
        x=by_id[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                           tuple(rec(p) for p in x["parameterTypeIds"]))
    return rec(tid)
header=root/"dev/src/gpu_compile/native_identifier_run_lookup.hpp"
def header_entities(graph,name,defined):
    ids={x["entityId"] for x in graph["declarations"] if Path(x["file"]).resolve()==header}
    return [e for e in graph["entities"] if e["id"] in ids and e["kind"]=="function" and e["name"]==name and e["defined"]==defined]
calls={}
for name,symbol in api.items():
    defs=header_entities(pt,name,True);assert defs
    types={shape(pt,e["typeId"]) for e in defs}
    ids={e["id"] for e in header_entities(t,name,False) if shape(t,e["typeId"]) in types}
    assert ids
    relocs=re.findall(r"\bR_X86_64_\w+\s+\S+\s+"+re.escape(symbol)+r"(?:\s|$)",craw)
    assert relocs
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
    if name=="find":assert sites
    # Actual frontend retains constructor declaration/type but does not
    # necessarily expose a constructor directCall expression. Physical
    # constructor call relocations are required, no invented typed sites.
    calls[symbol]={"typedEntities":sorted(ids),"typedDirectSites":len(sites),"physicalCallRelocations":len(relocs)}
summary.update({"consumerBytes":consumer.stat().st_size,"consumerEhTpoff32":ctls,
                "consumerSharedHeaders":shared,"api":calls,"typedWork":t["work"],
                "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,consumer,obj,"--linker=cxclinker","--link-facts",lh,"-o",app],0)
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
summary.update({"groups":17,"orderedGrowthRuns":64,"actualOwnerMappings":maps,"actualOwnerReleases":unmaps,
                "elapsedNs":time.monotonic_ns()-started});save();print(json.dumps(summary))
