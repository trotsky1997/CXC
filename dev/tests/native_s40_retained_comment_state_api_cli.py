#!/usr/bin/env python3
"""Ordinary Native consumer of two retained genuine original comment and lexical-state providers."""
import argparse,collections,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--retained-consumer",action="store_true")
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
def load(path):return json.loads(path.read_text())
prior=r/"comment-boundaries-cpu-original-cp77";o=load(prior/"observation.json")
assert sdk.name.startswith("installed-g1-cp78-")
if a.retained_consumer:assert sdk.name=="installed-g1-cp78-expected-projection-layout-runtime"
assert o["scope"]=="ordinary-native-original-comment-boundaries-cpu" and o["rc"]==0
assert not o["strictClaim"] and o["linkActions"]==o["targetActions"]==0 and o["inventoryFlags"]==[]
assert o["sourceBytes"]==42 and o["actualImplementationBytes"]==8862 and o["objectBytes"]==63440
prod=root/"dev/src/gpu_compile/native_comment_boundaries_cpu.cpp";pc=root/"dev/src/gpu_compile/lexical_comment_boundaries.cu"
assert prod.stat().st_size==42 and pc.stat().st_size==8862
obj=prior/"actual.obj";assert obj.stat().st_size==63440
old=Path(o["argv"][0]).resolve(strict=True).parent.parent
pt=load(prior/"typed.json");pd=load(prior/"dependencies.json");pg=load(prior/"diagnostics.json")
assert pt["accepted"] and pt["safety"]=="ordinary-native" and pd["accepted"] and pd["complete"]
assert Path(pd["source"])==prod and Path(pd["object"])==obj and pd["objectBytes"]==63440
assert pg["accepted"] and pg["complete"] and pg["diagnosticCount"]==0
assert all(x in o["argv"] for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(old/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-c",str(prod)))
api={"comment_boundaries":"_ZN3cxc11gpu_compile18comment_boundariesERKSsRKNS0_19LexicalStateColumnsERKSt6vectorINS0_12CommentQueryESaIS7_EENS0_6DeviceE",
     "comment_boundaries_cpu":"_ZN3cxc11gpu_compile22comment_boundaries_cpuERKSsRKNS0_19LexicalStateColumnsERKSt6vectorINS0_12CommentQueryESaIS7_EE"}
assert o["actualExports"]==api
producer=r/"lexical-state-columns-original-cp66";io=load(producer/"observation.json")
assert io["scope"]=="ordinary-native-original-lexical-state-columns" and io["rc"]==0
assert not io["strictClaim"] and io["linkActions"]==io["targetActions"]==0 and io["inventoryFlags"]==[]
assert io["sourceBytes"]==1519 and io["objectBytes"]==58448
ip=root/"dev/src/gpu_compile/lexical_state_columns.cpp";assert ip.stat().st_size==1519
iobj=producer/"actual.obj";assert iobj.stat().st_size==58448
iold=Path(io["argv"][0]).resolve(strict=True).parent.parent
it=load(producer/"typed.json");idep=load(producer/"dependencies.json");ig=load(producer/"diagnostics.json")
assert it["accepted"] and it["safety"]=="ordinary-native" and idep["accepted"] and idep["complete"]
assert Path(idep["source"])==ip and Path(idep["object"])==iobj and idep["objectBytes"]==58448
assert ig["accepted"] and ig["complete"] and ig["diagnosticCount"]==0
assert all(x in io["argv"] for x in ("--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
    "--sysroot="+str(iold/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-c",str(ip)))
iapi={"lexical_state_columns_cpu":"_ZN3cxc11gpu_compile25lexical_state_columns_cpuERKSsm"}
assert io["actualExport"]=="_ZN3cxc11gpu_compile21lexical_state_columnsERKSsNS0_6DeviceEm"
out=a.directory.resolve();started=time.monotonic_ns()
if a.retained_consumer:
    assert out==r/"retained-comment-state-api-cp79"
    past=load(out/"observation.json")
    assert (out/"consumer.obj").stat().st_size==82056
    assert set(past["actions"])=={"consumer"} and past["actions"]["consumer"]["rc"]==0
    assert past["actions"]["consumer"]["elapsedNs"]==4550241893
    assert not (out/"link.json").exists() and not (out/"witness.app").exists()
else:
    past=None;out.mkdir(parents=True,exist_ok=False)
def physical(path,label,kind):
    with path.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    report=out/(label+"-symbols.txt")
    if a.retained_consumer and label in ("comment","state","consumer"):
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
irecorded={}
for row in idep["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),iold)
    assert k is not None
    irecorded[k]=(row["bytes"],str(path))
shared_providers={};delta={}
iterator="sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp"
vector="sdk:usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp"
def remove_insert(new,marker,ending,n,lines):
    pos=new.index(marker);end=new.index(ending,pos)+len(ending);inserted=new[pos:end]
    assert len(inserted)==n and inserted.count(b"\n")==lines
    return new[:pos]+new[end:]
for k in set(irecorded)&set(recorded):
    if irecorded[k][0]!=recorded[k][0]:
        assert k in (iterator,vector),(k,irecorded[k],recorded[k])
        delta[k]=(irecorded[k][0],recorded[k][0])
    shared_providers[k]=(irecorded[k][0],recorded[k][0])
assert delta=={iterator:(4011,6759),vector:(21953,30479)}
olditer=Path(irecorded[iterator][1]).read_bytes();newiter=Path(recorded[iterator][1]).read_bytes()
assert remove_insert(remove_insert(newiter,b"\n// Signed selected distance.",b"\n}\n\n",1459,31),
                     b"\n// Genuine inverse movement on a copied iterator.",b"\n}\n\n",1289,26)==olditer
# Actual vector nonadditive trait change: check complete-type runtime body
# normalization and physical equivalence, not general ABI acceptance.
vo=Path(irecorded[vector][1]).read_text();vn=Path(recorded[vector][1]).read_text()
def runtime_owner(text):
    text=text[text.index("class owner"):]
    text=re.sub(r"//[^\n]*","",text);text=re.sub(r"static_assert\([^;]*\);","",text)
    text=text.replace("owner() noexcept = default;","owner() noexcept {}").replace("vector() noexcept = default;","vector() noexcept {}")
    return re.sub(r"\s+","",text)
assert runtime_owner(vn).replace("~vector()noexcept{}","")==runtime_owner(vo)
assert runtime_owner(vn).count("~vector()noexcept{}")==1
for k,n in (("source:gpu_compile/lexical_state_columns.hpp",1485),("source:gpu_compile/stages.hpp",2320),
    ("sdk:usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp",17302),
    ("sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/native_allocation_api.hpp",459)):
    assert shared_providers[k]==(n,n)
# Both real graphs have typed concrete owner fields in exact owner source.
def concrete_fields(t):
    es={e["id"]:e for e in t["entities"]};ts={x["id"]:x for x in t["types"]}
    ds={es[d["entityId"]]["name"]:es[d["entityId"]] for d in t["declarations"]
        if Path(d["file"]).name=="native_vector.hpp" and es[d["entityId"]]["name"] in ("bytes_","size_","cap_")}
    assert set(ds)=={"bytes_","size_","cap_"}
    b=ts[ds["bytes_"]["typeId"]];assert b["kind"]=="pointer" and ts[b["elementTypeId"]]["fundamental"]=="unsigned char"
    assert all(ts[ds[k]["typeId"]]["fundamental"]=="unsigned long int" for k in ("size_","cap_"))
concrete_fields(pt);concrete_fields(it)
def weak_bodies(p):
    raw=p.read_bytes();assert raw[:6]==b"\x7fELF\x02\x01"
    eh=struct.unpack_from("<16sHHIQQQIHHHHHH",raw,0);shoff,ent,num=eh[6],eh[11],eh[12]
    assert ent==64
    sec=[struct.unpack_from("<IIQQQQIIQQ",raw,shoff+64*i) for i in range(num)]
    def content(i):return raw[sec[i][4]:sec[i][4]+sec[i][5]]
    def z(s,i):return s[i:s.index(b"\0",i)].decode()
    names=[z(content(eh[13]),s[0]) for s in sec]
    symidx=next(i for i,s in enumerate(sec) if s[1]==2);symsec=sec[symidx];strs=content(symsec[6]);sr=content(symidx)
    syms=[]
    for off in range(0,len(sr),24):
        n,info,other,idx,v,size=struct.unpack_from("<IBBHQQ",sr,off)
        syms.append((z(strs,n),info,idx,v,size))
    rel={}
    for i,s in enumerate(sec):
        if s[1]!=4:continue
        assert s[6]==symidx
        for off in range(0,s[5],24):
            roff,ri,add=struct.unpack_from("<QQq",raw,s[4]+off);rs=syms[ri>>32]
            name=rs[0] or (names[rs[2]] if rs[2]<num else "")
            rel.setdefault(s[7],[]).append((roff,ri&0xffffffff,name,add))
    result={}
    for n,info,idx,v,size in syms:
        if info>>4!=2 or (info&15) not in (0,1,2) or not n or not 0<idx<num:continue
        assert n not in result
        data=b"\0"*size if sec[idx][1]==8 else content(idx)[v:v+size]
        assert len(data)==size
        rr=sorted((o-v,kind,name,add) for o,kind,name,add in rel.get(idx,[]) if v<=o<v+size)
        result[n]=(size,data,rr)
    return result
cw0,sw0=weak_bodies(obj),weak_bodies(iobj)
same=set(cw0)&set(sw0);assert len(cw0)==142 and len(sw0)==133 and len(same)==78
assert all(cw0[n]==sw0[n] for n in same)
im,sy,w,tls,raw=physical(obj,"comment",1)
assert set(api.values())<=sy and not set(api.values())&w
assert im==set(o["namedPhysicalImports"]) and tls==162 and len(w)==142 and not any(x.startswith(("_ZN3cxc","_ZNK3cxc")) for x in im)
iim,isy,iw,itls,iraw=physical(iobj,"state",1)
assert set(iapi.values())<=isy and not set(iapi.values())&iw
assert iim==set(io["namedPhysicalImports"]) and itls==154 and len(iw)==133 and not any(x.startswith(("_ZN3cxc","_ZNK3cxc")) for x in iim)
assert not sy&isy and not (set(api.values())|set(iapi.values()))&(w|iw)
# Current reference shared extents use newer concrete comment provider where
# old and new vector/iterator have already been classified physically.
recorded={**irecorded,**recorded}
summary={"scope":"ordinary-native-retained-comment-state-api","strictClaim":False,
         "fullNativeStrictSelfBootstrapAccepted":False,"providerCompileReplayed":False,
         "providers":{"comment":{"source":str(prod),"sourceBytes":42,"implementation":str(pc),"implementationBytes":8862,
                     "object":str(obj),"objectBytes":63440,"compiler":o["argv"][0],"namedImports":sorted(im),
                     "strongExports":sorted(sy),"weakExports":sorted(w),"ehTpoff32":tls},
                     "state":{"source":str(ip),"sourceBytes":1519,"object":str(iobj),"objectBytes":58448,
                     "compiler":io["argv"][0],"namedImports":sorted(iim),"strongExports":sorted(isy),
                     "weakExports":sorted(iw),"ehTpoff32":itls}},
         "sharedProviderHeaders":shared_providers,"classifiedProviderDeltas":delta,
         "sharedWeakExactByteRelocationDefinitions":sorted(same),"namedProjectProviderEdges":[],
         "actions":{}}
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
src=root/"dev/tests/fixtures/native_comment_boundary_api/main.cpp";consumer=out/"consumer.obj"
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
shared={};current_deltas={}
additions={
"sdk:usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp":(17302,17547,5287,
b"    // The first byte is readable only for a nonempty owner. This\n"
b"    // single-character predicate is counted and does not scan or borrow.\n"
b"    bool starts_with(char prefix) const noexcept {\n"
b"        return !empty() && data()[0] == prefix;\n"
b"    }\n"),
"sdk:usr/lib/cxc/freestanding-stdexcept/include/cx/native_stdexcept.hpp":(762,843,760,
b"inline overflow_error::overflow_error(const string& text):runtime_error(text) {}\n"),
"sdk:usr/lib/cxc/freestanding-stdexcept/include/cx/native_stdexcept_abi.hpp":(2786,3092,2784,
b"class overflow_error : public runtime_error {\npublic:\n"
b"    explicit overflow_error(const char*);\n"
b"    inline explicit overflow_error(const string&);\n"
b"    overflow_error(const overflow_error&) noexcept;\n"
b"    overflow_error& operator=(const overflow_error&) noexcept;\n"
b"    ~overflow_error() noexcept override;\n};\n")}
for row in d["inputs"]:
    path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),sdk)
    if k in recorded:
        if row["bytes"]!=recorded[k][0]:
            assert k in additions,(k,row["bytes"],recorded[k])
            former,current,offset,added=additions[k]
            assert (recorded[k][0],row["bytes"])==(former,current) and len(added)==current-former
            now=path.read_bytes();before=Path(recorded[k][1]).read_bytes()
            assert now[offset:offset+len(added)]==added and now[:offset]+now[offset+len(added):]==before
            current_deltas[k]={"prior":former,"current":current,"addedBytes":len(added),"offset":offset,"noOldBytesChanged":True}
        shared[k]=row["bytes"]
    else:assert k is not None or path.resolve(strict=True)==src
for h in ("lexical_comment_boundaries.hpp","lexical_state_columns.hpp","stages.hpp"):
    assert shared["source:gpu_compile/"+h]==recorded["source:gpu_compile/"+h][0]
ci,cs,cw,ctls,craw=physical(consumer,"consumer",1)
concrete_fields(t)
# If exact prior measured current additions are present, check their actual
# relevant non-demand again in this new typed consumer and physical objects.
if current_deltas:
    assert set(current_deltas)==set(additions)
    es={e["id"]:e for e in t["entities"]};ts={x["id"]:x for x in t["types"]}
    char_ids={d["entityId"] for d in t["declarations"] if Path(d["file"]).name=="native_char_string.hpp" and d["line"]==116
              and es[d["entityId"]]["name"]=="starts_with"}
    assert len(char_ids)==1
    for i in char_ids:
        pids=ts[es[i]["typeId"]]["parameterTypeIds"]
        assert len(pids)==1 and ts[pids[0]]["fundamental"]=="char"
    overflow_ids={d["entityId"] for d in t["declarations"] if
        (Path(d["file"]).name=="native_stdexcept_abi.hpp" and 78<=d["line"]<=82)
        or (Path(d["file"]).name=="native_stdexcept.hpp" and d["line"]==15)}
    assert len(overflow_ids)==5
    fresh=char_ids|overflow_ids
    assert not any(es[i]["instantiated"] for i in fresh)
    assert not any(x["directCall"] and x["entityId"] in fresh for x in t["expressions"])
    assert all(not re.search(r"starts_with|overflow_error",(out/(label+"-symbols.txt")).read_text()) for label in ("comment","state","consumer"))
    summary["consumerAdditiveHeaderEvidence"]={"exactDeltas":current_deltas,"newCharTypedEntities":sorted(char_ids),
        "newOverflowTypedEntities":sorted(overflow_ids),"newRelevantInstantiations":0,"newRelevantDirectCalls":0,"physicalStartsWithOrOverflowSymbols":0}
def exact_local_literal(path,name,offset,extent):
    raw=path.read_bytes()
    eh=struct.unpack_from("<16sHHIQQQIHHHHHH",raw,0)
    assert raw[:6]==b"\x7fELF\x02\x01" and eh[11]==64
    sec=[struct.unpack_from("<IIQQQQIIQQ",raw,eh[6]+64*i) for i in range(eh[12])]
    def content(i):return raw[sec[i][4]:sec[i][4]+sec[i][5]]
    def z(st,i):return st[i:st.index(b"\0",i)].decode()
    names=[z(content(eh[13]),x[0]) for x in sec]
    si=next(i for i,x in enumerate(sec) if x[1]==2);st=content(sec[si][6]);sr=content(si)
    matches=[]
    for j in range(0,len(sr),24):
        n,info,other,idx,v,size=struct.unpack_from("<IBBHQQ",sr,j)
        if z(st,n)==name:matches.append((info,other,idx,v,size))
    assert len(matches)==1
    info,other,idx,v,size=matches[0]
    assert info==1 and other==0 and names[idx]==".rodata" and sec[idx][1]==1 and sec[idx][2]==2
    assert v==offset and size==42 and sec[idx][5]==extent and v+size<=extent
    data=content(idx)[v:v+size]
    assert data==b"selected vector capacity exceeds max_size\0"
    for x in sec:
        if x[1] not in (4,9) or x[7]!=idx:continue
        assert x[9] in (16,24)
        for j in range(x[4],x[4]+x[5],x[9]):
            ro=struct.unpack_from("<Q",raw,j)[0]
            assert not v<=ro<v+size
    return {"symbol":name,"offset":v,"size":size,"section":names[idx],"flags":2,
            "binding":"LOCAL","type":"OBJECT","literalBytes":data.decode("ascii"),"internalRelocations":0}
wb=weak_bodies(consumer);equivalence={}
for role,oldb in (("comment",cw0),("state",sw0)):
    overlap=set(wb)&set(oldb);assert overlap
    mismatches={n for n in overlap if wb[n]!=oldb[n]}
    if mismatches:
        special="_ZNKSt6vectorIN3cxc11gpu_compile22LexicalUnsupportedCaseESaIS2_EE12check_appendEm"
        assert a.retained_consumer and role=="state" and mismatches=={special}
        cur,prev=wb[special],oldb[special]
        assert cur[0]==prev[0]==105 and cur[1]==prev[1]
        assert len(cur[2])==len(prev[2])==8
        assert (62,2,"@__strlit__7",-4) in cur[2] and (62,2,"@__strlit__3",-4) in prev[2]
        assert sorted((62,2,"@__strlit__3",-4) if x==(62,2,"@__strlit__7",-4) else x for x in cur[2])==prev[2]
        nowlit=exact_local_literal(consumer,"@__strlit__7",145,187)
        oldlit=exact_local_literal(iobj,"@__strlit__3",74,116)
        assert nowlit["literalBytes"]==oldlit["literalBytes"]
        summary["exactOneLocalLiteralRelocationEquivalence"]={"function":special,"offset":62,"relocationType":"R_X86_64_PC32",
            "addend":-4,"current":nowlit,"prior":oldlit,"allOtherRelocationsAndCodeExact":True}
    equivalence[role]=sorted(overlap-mismatches)
if a.retained_consumer:assert "exactOneLocalLiteralRelocationEquivalence" in summary
summary["consumerSharedWeakExactByteRelocationDefinitions"]=equivalence
assert not cs&(sy|isy) and not (set(api.values())|set(iapi.values()))&cw
assert {x for x in ci if x.startswith(("_ZN3cxc","_ZNK3cxc"))}==set(api.values())|set(iapi.values())
def shape(graph,tid):
    by_id={x["id"]:x for x in graph["types"]}
    def rec(i):
        if i is None:return None
        x=by_id[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),
                           tuple(rec(p) for p in x["parameterTypeIds"]))
    return rec(tid)
def header_entities(graph,name,defined,header):
    ids={x["entityId"] for x in graph["declarations"] if Path(x["file"]).resolve()==header}
    return [e for e in graph["entities"] if e["id"] in ids and e["kind"]=="function" and e["name"]==name and e["defined"]==defined]
calls={}
for name,symbol in {**api,**iapi}.items():
    pg=pt if name in api else it
    header=root/"dev/src/gpu_compile"/("lexical_comment_boundaries.hpp" if name in api else "lexical_state_columns.hpp")
    defs=header_entities(pg,name,True,header);assert defs
    types={shape(pg,e["typeId"]) for e in defs}
    ids={e["id"] for e in header_entities(t,name,False,header) if shape(t,e["typeId"]) in types}
    assert ids
    relocs=re.findall(r"\bR_X86_64_\w+\s+\S+\s+"+re.escape(symbol)+r"(?:\s|$)",craw)
    assert relocs
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
    if name!="<constructor>":assert sites
    # Actual frontend retains constructor declaration/type but does not
    # necessarily expose a constructor directCall expression. Physical
    # constructor call relocations are required, no invented typed sites.
    calls[symbol]={"typedEntities":sorted(ids),"typedDirectSites":len(sites),"physicalCallRelocations":len(relocs)}
summary.update({"consumerBytes":consumer.stat().st_size,"consumerEhTpoff32":ctls,
                "consumerSharedHeaders":shared,"api":calls,"typedWork":t["work"],
                "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,consumer,obj,iobj,"--linker=cxclinker","--link-facts",lh,"-o",app],0)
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
summary.update({"groups":16,"orderedQueries":65,"actualOwnerMappings":maps,"actualOwnerReleases":unmaps,
                "elapsedNs":time.monotonic_ns()-started});save();print(json.dumps(summary))
