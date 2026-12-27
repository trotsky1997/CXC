#!/usr/bin/env python3
"""One ordinary CPU consumer of genuine retained native lexical hints closure."""
import argparse,collections,itertools,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
assert sdk.name.startswith("installed-g1-cp79-")
def load(path):return json.loads(path.read_text())
spec=(
("hints","lexical-hints-push-original-cp64","native_lexical_hints.cpp",4832,137288,295,512),
("splice","line-splice-columns-original-cp65","line_splice_columns.cpp",1138,40200,101,114),
("state","lexical-state-columns-original-cp66","lexical_state_columns.cpp",1519,58448,133,154),
("whitespace","horizontal-whitespace-runs-original-cp67","horizontal_whitespace_runs.cpp",1569,39720,99,118),
("decimal","physical-decimal-runs-push-original-cp68","physical_decimal_runs.cpp",3342,43496,103,134),
("quoted","simple-quoted-runs-push-original-cp71","simple_quoted_runs.cpp",3417,46584,112,126),
("lookup","identifier-run-lookup-utility-cp74","native_identifier_run_lookup.cpp",3854,32912,77,90),
("identifier","identifier-runs-cpu-original-cp76","native_identifier_runs_cpu.cpp",31,45168,108,132),
("comment","comment-boundaries-cpu-original-cp77","native_comment_boundaries_cpu.cpp",42,63440,142,162),
("stages","classify-original-cp62","stages.cpp",3143,46848,115,168),
("cpu","native-lowir-liveness-provider-resume","stages_cpu.cpp",5294,114776,258,350))
historical=load(r/"native-lowir-liveness-retained-link-corrected/observation.json")
assert historical["status"]=="accepted" and not historical["strict"] and not historical["gpu"]
assert {x["name"]:x["rc"] for x in historical["actions"]}=={"consumer":0,"link":0,"target":42}
assert any(x["object"]==str(r/"native-lowir-liveness-provider-resume/stages_cpu.obj") for x in historical["retained"])
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);started=time.monotonic_ns()
def physical(path,label,kind):
    with path.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(kind,62)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",path],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
    im=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
    sy=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    w=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+WEAK\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
    tls=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    if kind==1 and "__cppgm_eh_top" in im:
        assert tls and set(tls)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
    return im,sy,w,len(tls)
def identity(path,row):
    st=path.stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"]),(path,row)
def key(path,oldsdk):
    if path.is_relative_to(root/"dev/src"):return "source:"+str(path.relative_to(root/"dev/src"))
    if path.is_relative_to(oldsdk/"sysroot"):return "sdk:"+str(path.relative_to(oldsdk/"sysroot"))
    return None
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
providers={};typed={};imports={};strong={};weak={};weakcode={};recorded=collections.defaultdict(dict)
for role,name,basename,nbytes,obytes,nweak,ntls in spec:
    p=r/name;src=root/"dev/src/gpu_compile"/basename
    assert src.stat().st_size==nbytes
    if role=="cpu":
        old=load(p/"observation.json")
        assert old["scope"]=="actual-ordinary-native-cpu-liveness-provider-closure-continuation" and old["status"]=="providers-compiled"
        assert all(old[k] is False for k in ("strict","gpu","link","target","fullNativeStrictSelfBootstrapAccepted"))
        obs=next(x for x in old["actions"] if x["name"]=="stages_cpu")
        assert obs["rc"]==0 and obs["objectExists"] and obs["objectBytes"]==obytes
        obj=p/"stages_cpu.obj";dep=load(p/"stages_cpu.dependencies.json");g=load(p/"stages_cpu.diagnostics.json")
    else:
        obs=load(p/"observation.json")
        assert obs["rc"]==0 and obs["sourceBytes"]==nbytes and obs["objectBytes"]==obytes
        assert obs["inventoryFlags"]==[] and not obs["strictClaim"] and obs["linkActions"]==obs["targetActions"]==0
        obj=p/"actual.obj";dep=load(p/"dependencies.json");g=load(p/"diagnostics.json")
        t=load(p/"typed.json");assert t["accepted"] and t["safety"]=="ordinary-native";typed[role]=t
    assert dep["accepted"] and dep["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    assert Path(dep["source"])==src and Path(dep["object"])==obj and obj.stat().st_size==dep["objectBytes"]==obytes
    argv=obs["argv"];oldsdk=Path(argv[0]).resolve(strict=True).parent.parent
    assert "--strict" not in argv and all(x in argv for x in ("--backend=native","--target=linux","--compile-device=cpu",
        "-std=c++23","--sysroot="+str(oldsdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0","-c",str(src)))
    for row in dep["inputs"]:
        path=Path(row["path"]);identity(path,row);k=key(path.resolve(strict=True),oldsdk)
        assert k is not None
        recorded[k][role]=(row["bytes"],str(path))
    im,sy,w,tls=physical(obj,role,1)
    assert tls==ntls and len(w)==nweak and not sy&set().union(*strong.values())
    if role!="cpu":assert im==set(obs["namedPhysicalImports"])
    assert not any(x.startswith(("cuda","__cuda","cuLaunch")) for x in im)
    imports[role]=im;strong[role]=sy;weak[role]=w;weakcode[role]=weak_bodies(obj)
    assert set(weakcode[role])==w
    providers[role]={"object":str(obj),"objectBytes":obytes,"source":str(src),"sourceBytes":nbytes,
        "compiler":argv[0],"typedFactsRetained":role in typed,"namedImports":sorted(im),
        "strongExports":sorted(sy),"weakExports":sorted(w),"ehTpoff32":tls}
assert recorded["source:gpu_compile/identifier_runs.cu"]["identifier"][0]==5835
assert recorded["source:gpu_compile/lexical_comment_boundaries.cu"]["comment"][0]==8862
# Exact required direct and transitive project closure, no weak substitute.
edges={
 ("hints","identifier","_ZN3cxc11gpu_compile15identifier_runsERKSt6vectorINS0_14IdentifierByteESaIS2_EENS0_6DeviceE"),
 ("hints","comment","_ZN3cxc11gpu_compile18comment_boundariesERKSsRKNS0_19LexicalStateColumnsERKSt6vectorINS0_12CommentQueryESaIS7_EENS0_6DeviceE"),
 ("hints","quoted","_ZN3cxc11gpu_compile18simple_quoted_runsERKSsRKNS0_19LexicalStateColumnsENS0_6DeviceE"),
 ("hints","splice","_ZN3cxc11gpu_compile19line_splice_columnsERKSsNS0_6DeviceE"),
 ("hints","state","_ZN3cxc11gpu_compile21lexical_state_columnsERKSsNS0_6DeviceEm"),
 ("hints","decimal","_ZN3cxc11gpu_compile21physical_decimal_runsERKSsNS0_6DeviceE"),
 ("hints","lookup","_ZN3cxc11gpu_compile25NativeIdentifierRunLookupC1ESsNS0_14IdentifierRunsE"),
 ("hints","lookup","_ZNK3cxc11gpu_compile25NativeIdentifierRunLookup4findEmRSt17basic_string_viewIcSt11char_traitsIcEE"),
 ("hints","whitespace","_ZN3cxc11gpu_compile26horizontal_whitespace_runsERKSsNS0_6DeviceE"),
 ("whitespace","stages","_ZN3cxc11gpu_compile17gpu_backend_builtEv"),
 ("decimal","stages","_ZN3cxc11gpu_compile17gpu_backend_builtEv"),
 ("quoted","stages","_ZN3cxc11gpu_compile17gpu_backend_builtEv"),
 ("stages","cpu","_ZN3cxc11gpu_compile12classify_cpuERKSs"),
 ("stages","cpu","_ZN3cxc11gpu_compile8flow_cpuERKNS0_9FlowGraphEj"),
 ("cpu","stages","_ZN3cxc11gpu_compile11valid_graphERKNS0_9FlowGraphERSs")}
assert len(edges)==15
def project(s):return s.startswith(("_ZN3cxc","_ZNK3cxc"))
actual={(a,b,s) for a,im in imports.items() for s in im if project(s) for b,sy in strong.items() if s in sy}
assert actual==edges
assert {(a,s) for a,im in imports.items() for s in im if project(s)}=={(a,s) for a,b,s in edges}
assert not {s for a,b,s in edges}&set().union(*weak.values())
allstrong=set().union(*strong.values())
runtime=set().union(*imports.values())-allstrong
assert runtime=={"_ZNSt11logic_errorC1EPKcm","_ZNSt11logic_errorD1Ev","_ZNSt12length_errorC1EPKc",
"_ZNSt12length_errorD1Ev","_ZNSt9bad_allocD1Ev","_ZNSt9exceptionD2Ev","_ZSt9terminatev","_ZTISt12length_error",
"_ZTISt9bad_alloc","_ZTVSt9bad_alloc","_ZTVSt9exception","__cppgm_eh_catch","__cppgm_eh_dispatch",
"__cppgm_eh_payload","__cppgm_eh_selector","__cppgm_eh_top","__cxa_allocate_exception","__cxa_begin_catch",
"__cxa_end_catch","__cxa_rethrow","__cxa_throw","free","malloc","memcpy","memmove","memset","strlen"}
# The only five measured provider-pair differences are known local immutable
# string literal identities, not code/runtime ABI changes.
append="_ZNKSt6vectorIN2cx2rt4pairIjjEESaIS3_EE12check_appendEm"
length="_ZNKSt6vectorIhSaIhEE12check_lengthEm"
aliases={
("hints","decimal",append):(62,"@__strlit__2","@__strlit__4"),
("hints","quoted",append):(62,"@__strlit__2","@__strlit__5"),
("splice","whitespace",length):(38,"@__strlit__2","@__strlit__3"),
("whitespace","cpu",length):(38,"@__strlit__3","@__strlit__2"),
("decimal","quoted",append):(62,"@__strlit__4","@__strlit__5")}
literal_positions={
("cpu","@__strlit__2"):(44,86),("decimal","@__strlit__4"):(128,170),
("hints","@__strlit__2"):(38,80),("quoted","@__strlit__5"):(164,206),
("splice","@__strlit__2"):(40,82),("whitespace","@__strlit__3"):(87,129)}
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
comparisons=0;exact=0;semantic=[]
for left,right in itertools.combinations(providers,2):
    both=set(weakcode[left])&set(weakcode[right])
    comparisons+=len(both)
    for n in sorted(both):
        x,y=weakcode[left][n],weakcode[right][n]
        if x==y:exact+=1;continue
        alias=(left,right,n);assert alias in aliases,alias
        offset,lname,rname=aliases[alias]
        assert x[0]==y[0]==(105 if n==append else 77) and x[1]==y[1]
        assert len(x[2])==len(y[2])==(8 if n==append else 7)
        assert (offset,2,lname,-4) in x[2] and (offset,2,rname,-4) in y[2]
        assert sorted((offset,2,rname,-4) if q==(offset,2,lname,-4) else q for q in x[2])==y[2]
        l=exact_local_literal(Path(providers[left]["object"]),lname,*literal_positions[left,lname])
        rr=exact_local_literal(Path(providers[right]["object"]),rname,*literal_positions[right,rname])
        assert l["literalBytes"]==rr["literalBytes"]
        semantic.append({"left":left,"right":right,"symbol":n,"offset":offset,"type":"R_X86_64_PC32","addend":-4,
                         "leftLiteral":l,"rightLiteral":rr})
assert comparisons==3052 and exact==3047 and len(semantic)==5
assert {(x["left"],x["right"],x["symbol"]) for x in semantic}==set(aliases)
# Physical header provenance: all actual equal-size versions byte-identical;
# exact prior measured different extents only, no blanket header rule.
delta={
"sdk:usr/include/cstring":{270,286},
"sdk:usr/include/string.h":{849,1515},
"sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/float_parse.hpp":{680,882},
"sdk:usr/lib/cxc/freestanding-cstdlib/include/cx/freestanding_cstdlib.hpp":{1666,1823},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/type_traits_core.hpp":{665,2302},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/utility_core.hpp":{1047,1211},
"sdk:usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp":{21803,21953,30479},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp":{3490,3521,4011,6759},
"sdk:usr/lib/cxc/freestanding-headers/include/cx/native_string_view.hpp":{9517,10719}}
versions={};observed={}
for k,rows in recorded.items():
    versions[k]={}
    for size,path in rows.values():
        data=Path(path).read_bytes();assert len(data)==size
        if size in versions[k]:assert data==versions[k][size],(k,size,path)
        else:versions[k][size]=data
    if len(versions[k])>1:
        assert k in delta and set(versions[k])==delta[k],(k,rows)
        observed[k]=rows
assert set(observed)==set(delta)
def remove_lines(data,marker,nlines,nbytes):
    pos=data.index(marker);end=pos
    for _ in range(nlines):end=data.index(b"\n",end)+1
    assert end-pos==nbytes
    return data[:pos]+data[end:]
i=versions["sdk:usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp"]
assert remove_lines(i[3521],b"struct output_iterator_tag {};",1,31)==i[3490]
assert remove_lines(i[4011],b"\n// Return the displaced iterator",12,490)==i[3521]
v=remove_lines(i[6759],b"\n// Signed selected distance.",31,1459)
assert remove_lines(v,b"\n// Genuine inverse movement on a copied iterator.",26,1289)==i[4011]
view=versions["sdk:usr/lib/cxc/freestanding-headers/include/cx/native_string_view.hpp"]
assert remove_lines(remove_lines(view[10719],b"    // Counted substring search:",18,846),
                    b"    // Nonempty view precondition.",9,356)==view[9517]
vv=versions["sdk:usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp"]
assert vv[21953][:len(vv[21803])]==vv[21803]
def runtime_owner(text):
    text=text[text.index("class owner"):]
    text=re.sub(r"//[^\n]*","",text);text=re.sub(r"static_assert\([^;]*\);","",text)
    text=text.replace("owner() noexcept = default;","owner() noexcept {}").replace("vector() noexcept = default;","vector() noexcept {}")
    return re.sub(r"\s+","",text)
assert runtime_owner(vv[30479].decode()).replace("~vector()noexcept{}","")==runtime_owner(vv[21953].decode())
# Actual typed movement and view additions are not called by product paths.
def check_non_demand(graph):
    ids={e["id"] for e in graph["entities"] if e["kind"]=="function" and e["name"] in {"advance","next","prev","distance"}}
    assert not any(e["instantiated"] for e in graph["entities"] if e["id"] in ids)
    assert not any(x["directCall"] and x["entityId"] in ids for x in graph["expressions"])
    es={e["id"]:e for e in graph["entities"]};ts={x["id"]:x for x in graph["types"]}
    ids=set()
    for d in graph["declarations"]:
        e=es[d["entityId"]]
        if Path(d["file"]).name!="native_string_view.hpp" or e["kind"]!="function":continue
        if e["name"] in ("front","back"):ids.add(e["id"])
        if e["name"]=="find" and ts[e["typeId"]]["parameterTypeIds"] and ts[ts[e["typeId"]]["parameterTypeIds"][0]]["kind"] in ("class","pointer"):ids.add(e["id"])
    assert not any(es[i]["instantiated"] for i in ids)
    assert not any(x["directCall"] and x["entityId"] in ids and Path(x["file"]).name!="native_string_view.hpp" for x in graph["expressions"])
for t in typed.values():check_non_demand(t)
summary={"scope":"ordinary-native-retained-native-hints-api","strictClaim":False,"fullNativeStrictSelfBootstrapAccepted":False,
         "providerCompileReplayed":False,"providers":providers,"projectEdges":sorted(edges),
         "sharedWeakComparisons":comparisons,"exactWeakMatches":exact,"exactLocalLiteralAliases":semantic,
         "classifiedProviderHeaderDifferences":observed,"actions":{}}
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
src=root/"dev/tests/fixtures/native_hints_api/main.cpp";consumer=out/"consumer.obj"
typedpath=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typedpath),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",consumer],0)
t=load(typedpath);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0 and consumer.stat().st_size==d["objectBytes"]
shared={};current_deltas={}
additions={
"sdk:usr/lib/cxc/freestanding-string/include/cx/native_char_string.hpp":(17302,18090,5287,
b"    // The first byte is readable only for a nonempty owner. This\n    // single-character predicate is counted and does not scan or borrow.\n    bool starts_with(char prefix) const noexcept {\n        return !empty() && data()[0] == prefix;\n    }\n    // The caller supplies a live NUL-terminated sequence. Compare\n    // only the needed bytes, never scan past a mismatch or NUL,\n    // and never read an owner byte outside its counted extent.\n    bool starts_with(const char* prefix) const {\n        require(prefix != nullptr);\n        const size_type count = size();\n        for(size_type i=0;i<count;++i) {\n            const char wanted=prefix[i];\n            if(wanted=='\\0')return true;\n            if(data()[i]!=wanted)return false;\n        }\n        return prefix[count]=='\\0';\n    }\n"),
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
    if k in versions:
        now=path.read_bytes()
        if row["bytes"] in versions[k]:
            assert now==versions[k][row["bytes"]]
        else:
            assert k in additions,(k,row["bytes"],sorted(versions[k]))
            former,current,offset,added=additions[k]
            assert former in versions[k] and row["bytes"]==current and len(added)==current-former
            assert now[offset:offset+len(added)]==added and now[:offset]+now[offset+len(added):]==versions[k][former]
            current_deltas[k]={"prior":former,"current":current,"addedBytes":len(added),"offset":offset,"noOldBytesChanged":True}
        shared[k]=row["bytes"]
    else:assert k is not None or path.resolve(strict=True)==src
assert "source:gpu_compile/native_lexical_hints.hpp" in shared and shared["source:gpu_compile/stages.hpp"]==2320
ci,cs,cw,ctls=physical(consumer,"consumer",1)
check_non_demand(t)
if current_deltas:
    assert set(current_deltas)==set(additions)
    es={e["id"]:e for e in t["entities"]};ts={x["id"]:x for x in t["types"]}
    char_ids={d["entityId"] for d in t["declarations"] if Path(d["file"]).name=="native_char_string.hpp" and d["line"] in (116,122) and es[d["entityId"]]["name"]=="starts_with"}
    assert len(char_ids)==2
    kinds=set()
    for i in char_ids:
        pids=ts[es[i]["typeId"]]["parameterTypeIds"];assert len(pids)==1
        q=ts[pids[0]]
        if q["kind"]=="fundamental":assert q["fundamental"]=="char"
        else:assert q["kind"]=="pointer" and ts[q["elementTypeId"]]["fundamental"]=="char"
        kinds.add(q["kind"])
    assert kinds=={"fundamental","pointer"}
    overflow_ids={d["entityId"] for d in t["declarations"] if
        (Path(d["file"]).name=="native_stdexcept_abi.hpp" and 78<=d["line"]<=82)
        or (Path(d["file"]).name=="native_stdexcept.hpp" and d["line"]==15)}
    assert len(overflow_ids)==5
    fresh=char_ids|overflow_ids
    assert not any(es[i]["instantiated"] for i in fresh)
    assert not any(x["directCall"] and x["entityId"] in fresh for x in t["expressions"])
    assert all(not re.search(r"starts_with|overflow_error",(out/(label+"-symbols.txt")).read_text()) for label in (*providers,"consumer"))
    summary["consumerAdditiveHeaderEvidence"]={"exactDeltas":current_deltas,"newCharTypedEntities":sorted(char_ids),
        "newOverflowTypedEntities":sorted(overflow_ids),"newRelevantInstantiations":0,"newRelevantDirectCalls":0,"physicalStartsWithOrOverflowSymbols":0}
wb=weak_bodies(consumer);equivalence={}
for role,old in weakcode.items():
    overlap=set(wb)&set(old)
    assert all(wb[n]==old[n] for n in overlap),role
    equivalence[role]=sorted(overlap)
summary["consumerSharedWeakExactByteRelocationDefinitions"]=equivalence
api={"classify":("stages","stages.hpp","_ZN3cxc11gpu_compile8classifyERKSsNS0_6DeviceE"),
     "native_lexical_hints":("hints","native_lexical_hints.hpp","_ZN3cxc11gpu_compile20native_lexical_hintsERKSsRKSt6vectorINS0_9ByteClassESaIS4_EENS0_6DeviceEb")}
assert not cs&allstrong and {s for s in ci if project(s)}=={v[2] for v in api.values()}
def shape(graph,tid):
    by={x["id"]:x for x in graph["types"]}
    def rec(i):
        if i is None:return None
        x=by[i];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),tuple(rec(p) for p in x["parameterTypeIds"]))
    return rec(tid)
def ents(graph,name,defined,header):
    ids={x["entityId"] for x in graph["declarations"] if Path(x["file"]).resolve()==header}
    return [e for e in graph["entities"] if e["id"] in ids and e["kind"]=="function" and e["name"]==name and e["defined"]==defined]
calls={}
raw=(out/"consumer-symbols.txt").read_text()
for name,(role,h,symbol) in api.items():
    assert symbol in ci and symbol in strong[role] and symbol not in cw
    header=root/"dev/src/gpu_compile"/h;pt=typed[role]
    expected={shape(pt,e["typeId"]) for e in ents(pt,name,True,header)}
    ids={e["id"] for e in ents(t,name,False,header) if shape(t,e["typeId"]) in expected}
    sites=[x for x in t["expressions"] if x["directCall"] and x["entityId"] in ids and Path(x["file"]).resolve()==src]
    relocs=re.findall(r"\bR_X86_64_\w+\s+\S+\s+"+re.escape(symbol)+r"(?:\s|$)",raw)
    assert sites and relocs
    calls[symbol]={"typedDirectSites":len(sites),"physicalCallRelocations":len(relocs)}
summary.update({"consumerBytes":consumer.stat().st_size,"consumerEhTpoff32":ctls,
                "consumerSharedHeaders":shared,"api":calls,"typedWork":t["work"],
                "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,consumer,*(Path(v["object"]) for v in providers.values()),"--linker=cxclinker","--link-facts",lh,"-o",app],0)
proof=load(lh)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkRoot"]==str(sdk) and not physical(app,"final-image",2)[0]
summary.update({"linkProof":proof,"imageBytes":app.stat().st_size});save()
q,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
assert q.stdout==q.stderr==b""
maps=re.findall(r"\bmmap\(NULL, (\d+), [^\n]*MAP_ANONYMOUS[^\n]*\) = (0x[0-9a-f]+)",raw)
unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+=\s+0",raw)
assert maps and collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps),(maps,unmaps)
summary.update({"groups":19,"growthRecordsEach":64,"actualOwnerMappings":maps,"actualOwnerReleases":unmaps,
                "elapsedNs":time.monotonic_ns()-started});save();print(json.dumps(summary))
