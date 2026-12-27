#!/usr/bin/env python3
"""Actual retained three-object PostTokenWriter API, no provider replay."""
import argparse,collections,itertools,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","receipts","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=a.source_root.resolve(strict=True);r=a.receipts.resolve(strict=True)
assert sdk.name=="installed-g1-cp103-provider-preopt-data-runtime"
def load(p):return json.loads(p.read_text())
fixture=root/"dev/tests/fixtures/native_posttoken_counted_writer/main.cpp"
assert fixture.stat().st_size==3695
header=root/"dev/src/lex/post_token_writer.h"
writer=r/"posttoken-writer-counted-original-cp113"
named=r/"posttoken-matching-naming-providers-cp114";no=load(named/"observation.json")
assert no["scope"]=="ordinary-native-posttoken-naming-providers" and no["selectedSdk"]==str(sdk)
assert no["linkActions"]==no["targetActions"]==0 and not no["strictClaim"]
assert set(no["actions"])=={"token_kind","fundamental_type"}
paths={"writer":writer,"token_kind":named/"token_kind","fundamental_type":named/"fundamental_type"}
sizes={"writer":31336,"token_kind":30496,"fundamental_type":6696}
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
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


def symbols(raw):
    return (set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)),
            set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)[ \t]*$",raw,re.M)))
def identity(deps):
    v={}
    for x in deps["inputs"]:
        path=Path(x["path"]);st=path.stat()
        assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
        path=path.resolve(strict=True);assert path.is_relative_to(root/"dev") or path.is_relative_to(sdk/"sysroot")
        v[str(path)]=(st.st_dev,st.st_ino,st.st_size)
    return v
imports={};strong={};weak={};objs={};inputs={}
for name,folder in paths.items():
    o=load(folder/"observation.json");d=load(folder/"dependencies.json");t=load(folder/"typed.json");g=load(folder/"diagnostics.json")
    obj=folder/"actual.obj";src=Path(o["source"]).resolve(strict=True)
    assert o["rc"]==0 and o["attempted"]==1 and o["objectBytes"]==obj.stat().st_size==sizes[name]
    assert o["sourceBytes"]==src.stat().st_size and o["linkActions"]==o["targetActions"]==0 and not o["strictClaim"]
    assert o["argv"]==[*base,"--typed-facts="+str(folder/"typed.json"),"--dependency-facts="+str(folder/"dependencies.json"),
         "--diagnostic-facts="+str(folder/"diagnostics.json"),"-c",str(src),"-o",str(obj)]
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and d["objectBytes"]==sizes[name]
    assert Path(d["source"])==src and Path(d["object"])==obj
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    trace=(folder/"compile.trace").read_text()
    assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)] and "execveat(" not in trace and "connect(" not in trace
    inputs[name]=identity(d);assert str(src) in inputs[name]
    raw=(folder/"physical-symbols.txt").read_text()
    imports[name],strong[name]=symbols(raw);weak[name]=weak_bodies(obj);objs[name]=obj
assert all(not strong[x]&strong[y] and not set(weak[x])&set(weak[y]) for x,y in itertools.combinations(paths,2))
assert [len(weak[x]) for x in paths]==[58,0,3]
edges=sorted((x,y,n) for x,y in itertools.permutations(paths,2) for n in imports[x]&strong[y])
assert edges==[("writer","fundamental_type","_Z19FundamentalTypeName15FundamentalType"),
               ("writer","token_kind","_Z13TokenKindName9TokenKind")]
runtime=set().union(*imports.values())-set().union(*strong.values())
assert runtime=={
 "_ZN2cx6native12output_flushERNS0_12OutputStreamE","_ZN2cx6native12output_writeERNS0_12OutputStreamEPKcm",
 "_ZNSt9bad_allocD1Ev","_ZNSt9exceptionD2Ev","_ZSt9terminatev","_ZTISt9bad_alloc","_ZTVSt9bad_alloc","_ZTVSt9exception",
 "__cppgm_eh_catch","__cppgm_eh_dispatch","__cppgm_eh_payload","__cppgm_eh_top","__cxa_allocate_exception",
 "__cxa_begin_catch","__cxa_throw","__cxa_guard_abort","__cxa_guard_acquire","__cxa_guard_release",
 "free","malloc","memcmp","memcpy","memmove","memset","strlen"}
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);started=time.monotonic_ns()
obs={"scope":"ordinary-native-retained-posttoken-writer-api","fixture":str(fixture),"selectedSdk":str(sdk),
     "providers":{n:{"object":str(objs[n]),"bytes":sizes[n]} for n in paths},"projectEdges":edges,
     "retainedWeakOverlaps":0,"retainedRuntimeImports":sorted(runtime),"providerCompileReplayed":False,
     "strictClaim":False,"wholeToolVerified":False,"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
def traced(label,argv,events):
    return ["/usr/bin/strace","-f","-qq","-s","4096","-e","trace="+events,"-o",str(out/(label+".trace")),*map(os.fspath,argv)]
def record(label,argv,rc,stdout,stderr,start):
    (out/(label+".stdout")).write_bytes(stdout);(out/(label+".stderr")).write_bytes(stderr)
    obs["actions"][label]={"argv":list(map(os.fspath,argv)),"rc":rc,"elapsedNs":time.monotonic_ns()-start};save()
    tr=(out/(label+".trace")).read_text()
    assert re.findall(r'execve\("([^"]+)"',tr)==[os.fspath(argv[0])] and "execveat(" not in tr and "connect(" not in tr
    return tr
def run(label,argv,rc,events="execve,execveat,connect",data=None,stdin=None,stdout=None):
    start=time.monotonic_ns()
    opts={"input":data} if data is not None else ({"stdin":stdin} if stdin is not None else {})
    q=subprocess.run(traced(label,argv,events),cwd=out,env=env,stdout=subprocess.PIPE if stdout is None else stdout,
                     stderr=subprocess.PIPE,timeout=120,**opts)
    tr=record(label,argv,q.returncode,q.stdout or b"",q.stderr,start)
    assert q.returncode==rc,(label,q.returncode,q.stdout,q.stderr)
    return q,tr
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("compile",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",fixture,"-o",obj],0)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert d["objectBytes"]==obj.stat().st_size
inputs["consumer"]=identity(d);assert {str(fixture),str(header)}<=set(inputs["consumer"])
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
imports["consumer"],strong["consumer"]=symbols(raw);weak["consumer"]=weak_bodies(obj)
assert "main" in strong["consumer"]
assert all(not strong["consumer"]&strong[n] for n in paths)
consumer_edges=sorted((n,x) for n in paths for x in imports["consumer"]&strong[n])
assert {x for n,x in consumer_edges}=={
 "_ZN15PostTokenWriterC1ERN2cx6native12OutputStreamE","_ZN15PostTokenWriterD1Ev","_ZN15PostTokenWriter5writeERK9PostToken",
 "_ZN15PostTokenWriter10write_lineERKSs","_ZN15PostTokenWriter5flushEv"}
assert all(n=="writer" for n,x in consumer_edges)
# Persist accepted consumer before actual closure comparison. No replay if
# a real discrepancy needs a separate exact correction.
obs.update({"consumerObjectBytes":obj.stat().st_size,"consumerEdges":consumer_edges,
            "consumerImports":sorted(imports["consumer"]),"typedWork":t["work"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")}});save()
shared=0
for n in paths:
    common=set(weak[n])&set(weak["consumer"]);shared+=len(common)
    for name in sorted(common):
        assert weak[n][name]==weak["consumer"][name],(n,name,"unclassified code/relocation mismatch")
    for name in set(inputs[n])&set(inputs["consumer"]):
        assert inputs[n][name]==inputs["consumer"][name]
obs["consumerExactWeakOverlaps"]=shared;save()
app=out/"witness.app";lh=out/"link.json"
run("internal-link",[*base,obj,*objs.values(),"--linker=cxclinker","--link-facts",lh,"-o",app],0)
proof=load(lh)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
assert proof["sdkRoot"]==str(sdk) and proof["sdkOutputMembersSelected"]>0 and proof["sdkStdioMembersSelected"]>0
with app.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(2,62)
obs.update({"imageBytes":app.stat().st_size,"linkProof":proof});save()
events="execve,execveat,connect,read,write,mmap,munmap"
def balance(label,tr):
    maps=re.findall(r"\bmmap\(NULL,\s*(\d+), [^\n]*MAP_ANONYMOUS[^\n]*\)\s*=\s*(0x[0-9a-f]+)",tr)
    unmaps=re.findall(r"\bmunmap\((0x[0-9a-f]+),\s*(\d+)\)\s*=\s*0",tr)
    assert collections.Counter((addr,n) for n,addr in maps)==collections.Counter(unmaps)
    obs["actions"][label].update({"ownerMappings":len(maps),"ownerReleases":len(unmaps),"ownerBytes":sum(int(n) for n,_ in maps)});save()
expected=(b"simple int KW_INT\n"
    b"identifier caf\xC3\xA9\n"
    b"literal 42 int 2A000000\n"
    b"literal 1.0f float 0000803F\n"
    b"literal 'x' char 78\n"
    b"invalid 'xy'\n"
    b'literal "x" array of 2 char 7800\n'
    b"literal 1.0fi _Complex float 000000000000803F\n"
    b"literal 12uwb unsigned _BitInt(11) 0C00\n"
    b"literal 12wb _BitInt(11) 0C00\n"
    b"user-defined-literal 42_u _u integer 42\n"
    b"user-defined-literal 1.0_u _u floating 1.0\n"
    b"user-defined-literal 'x'_u _u character char 78\n"
    b'user-defined-literal "x"_u _u string array of 2 char 7800\n'
    b"invalid a\x00\xE9\n"
    b"a\x00\xE9\n"
    b"eof\n")
assert expected.count(b"\n")==17
(out/"expected.bin").write_bytes(expected)
def write_returns(tr):
    return [int(x) for x in re.findall(r"\bwrite\(1, [^\n]*\)\s*=\s*(\d+)",tr)]
q,tr=run("normal",[app],42,events)
assert q.stdout==expected and q.stderr==b"" and sum(write_returns(tr))==len(expected)
balance("normal",tr)
q,tr=run("threshold",[app,"threshold"],42,events)
assert q.stdout==b"q"*65535+b"\ntail\n" and q.stderr==b""
assert write_returns(tr)==[65536,5]
balance("threshold",tr)
with open("/dev/full","wb") as f:q,tr=run("failure",[app,"failure"],42,events,stdout=f)
writes=re.findall(r"\bwrite\(1, [^\n]*\)\s*=\s*[^\n]+",tr)
assert q.stderr==b"" and len(writes)==1 and re.search(r", 65536\)\s*=\s*-1 ENOSPC",writes[0])
balance("failure",tr)
obs.update({"actualRecordCount":17,"actualRecordBytes":len(expected),"thresholdWrites":[65536,5],
            "failedWrites":1,"failureErrno":"ENOSPC","elapsedNs":time.monotonic_ns()-started});save()
print(json.dumps(obs))
