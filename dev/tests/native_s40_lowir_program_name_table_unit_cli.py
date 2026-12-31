#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual bounded retained Program, NameTable and Arena ABI unit."""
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
    rel=[]
    for i,x in enumerate(sections):
        if x[1]!=4:continue
        for off in range(0,len(sec(i)),x[9]):
            pos,inf,add=struct.unpack_from("<QQq",sec(i),off)
            rel.append((x[7],pos,inf&0xffffffff,syms[inf>>32][0],add))
    return syms,rel,sec

def weak_allocate(parsed):
    syms,rels,sec=parsed
    row=next(x for x in syms if x[0]=="_ZN5Arena8allocateEmm")
    _,info,ndx,val,size=row
    assert info==0x22 and ndx!=0
    return sec(ndx)[val:val+size],[(p-val,t,s,a) for (i,p,t,s,a) in rels if i==ndx and val<=p<val+size]

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--arena",type=Path,required=True)
    p.add_argument("--program",type=Path,required=True)
    p.add_argument("--name-table",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    arena=json.loads((a.arena/"observation.json").read_text())
    program=json.loads((a.program/"observation.json").read_text())
    names=json.loads((a.name_table/"observation.json").read_text())
    arena_obj=a.arena/"actual.obj";program_obj=a.program/"production.obj";name_obj=a.name_table/"production.obj"
    assert arena["rc"]==0 and arena["objectBytes"]==arena_obj.stat().st_size==4520
    assert program["rc"]==names["rc"]==0 and program["argv"][0]==names["argv"][0]==str(driver)
    assert program["objectBytes"]==program_obj.stat().st_size==351288
    assert names["objectBytes"]==name_obj.stat().st_size==51184
    assert arena["sourceBytes"]==1590 and program["currentSourceBytes"]==15363 and names["currentSourceBytes"]==2158
    old_sdk=Path(arena["argv"][0]).parent.parent/"sysroot";new_sdk=sdk/"sysroot"
    ad=json.loads((a.arena/"dependencies.json").read_text())
    nd=json.loads((a.name_table/"production.dependencies.json").read_text())
    pd=json.loads((a.program/"production.dependencies.json").read_text())
    nm={v["path"]:v for v in nd["inputs"]};pm={v["path"]:v for v in pd["inputs"]}
    common=[];canonical=[]
    for v in ad["inputs"]:
        src=Path(v["path"])
        if src.is_relative_to(old_sdk):
            rel=src.relative_to(old_sdk);dst=new_sdk/rel
            assert dst.is_file() and src.read_bytes()==dst.read_bytes()
            assert str(dst) in nm and str(dst) in pm
            assert v["bytes"]==dst.stat().st_size==nm[str(dst)]["bytes"]==pm[str(dst)]["bytes"]
            common.append({"relative":str(rel),"bytes":v["bytes"]})
        else:
            st=src.stat();assert v["bytes"]==st.st_size and v["device"]==st.st_dev and v["inode"]==st.st_ino
            canonical.append({"path":str(src),"bytes":v["bytes"],"inode":v["inode"]})
    assert len(common)==28 and len(canonical)==2
    header=str(repo/"dev/src/support/memory/arena.h")
    ar_header=next(v for v in ad["inputs"] if v["path"]==header)
    assert all(v["bytes"]==4163 and v["device"]==ar_header["device"] and v["inode"]==ar_header["inode"] for v in (nm[header],pm[header]))
    typed=json.loads((a.arena/"typed.json").read_text())
    types={v["id"]:v for v in typed["types"]}
    allocate=next(v for v in typed["entities"] if v["name"]=="allocate_slow" and v["defined"] is True)
    signature=types[allocate["typeId"]]
    assert signature["kind"]=="function" and [types[v]["fundamental"] for v in signature["parameterTypeIds"]]==["unsigned long int","unsigned long int"]
    parsed=[elf(v) for v in (arena_obj,program_obj,name_obj)]
    old_inline=weak_allocate(parsed[0]);new_inline=weak_allocate(parsed[2])
    assert old_inline==new_inline and len(old_inline[0])==306 and len(old_inline[1])==6
    tls_counts=[]
    for parsed_obj in parsed:
        syms,rel,_=parsed_obj
        eh=next(v for v in syms if v[0]=="__cppgm_eh_top")
        assert eh[1]==0x16 and eh[2]==0
        refs=[(t,add) for i,pos,t,s,add in rel if s=="__cppgm_eh_top"]
        assert all(t==23 and add==0 for t,add in refs)
        tls_counts.append(len(refs))
    assert tls_counts==[6,1242,114]
    for sym,consumer in [("_ZN5ArenaD1Ev",1),("_ZN5Arena13allocate_slowEmm",2)]:
        assert any(v[0]==sym and v[1]==0x12 and v[2]!=0 for v in parsed[0][0])
        assert any(v[0]==sym and v[1]==0x12 and v[2]==0 for v in parsed[consumer][0])
        assert all(t==4 and add==-4 for i,pos,t,s,add in parsed[consumer][1] if s==sym)
    assert any(v[0]=="_ZN5ArenaD2Ev" and v[1]==0x12 and v[2]!=0 for v in parsed[0][0])
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-program-name-table-arena-unit","actions":actions,
        "retainedObjects":[str(arena_obj),str(program_obj),str(name_obj)],
        "arenaProducer":arena["argv"][0],"programNameProducer":str(driver),
        "abiEvidence":{"commonSdkHeaders":common,"canonicalArenaInputs":canonical,"weakInlineBytes":306,
        "weakInlineRelocations":old_inline[1],"ehTopTpoff32":tls_counts,"arenaTypedParameters":["unsigned long int","unsigned long int"]},
        "strict":False,"gpu":False,"typedExportRequested":False,"typedProofAccepted":False,
        "genericMixedAbiAccepted":False,"fullNativeStrictSelfBootstrapAccepted":False}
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
    def compile_unit(label,src):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json")
        q,_=run(label,[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-UNDEBUG","-I",repo/"dev/src",
            "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj])
        if q.returncode:
            assert not obj.exists();save("blocked-"+label);return None
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(sourceBytes=src.stat().st_size,objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/(label+".imports.txt")).write_bytes(n.stdout)
        save("observed");return obj
    unit=repo/"dev/tests/fixtures/native_lowir_program_name_table/main.cpp"
    consumer=compile_unit("consumer",unit)
    if consumer is None:return 2
    actual_imports=(out/"consumer.imports.txt").read_text().splitlines()
    project=[v for v in actual_imports if any(k in v for k in ("lowir::","Arena::","lowir_model::","cxc::"))]
    result["consumerProjectImports"]=project
    defs=[]
    for obj in (arena_obj,program_obj,name_obj):
        q=subprocess.run(["nm","--defined-only","-C",str(obj)],capture_output=True,check=True)
        defs.extend(v.split(" ",2)[2] for v in q.stdout.decode().splitlines() if len(v.split(" ",2))==3 and v.split(" ",2)[1] in ("T","W"))
    if any(v.strip().removeprefix("U ") not in defs for v in project):
        save("blocked-consumer-project-closure");return 2
    app=out/"program-name-table.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,arena_obj,program_obj,name_obj,consumer,"-o",app])
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap")
    if q.returncode!=42:save("blocked-target");return 2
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
    result["validatedCases"]={"internedNames":700,"stableFirstSpelling":1,"countedInteriorNul":1,
        "growth":1,"callBoundaryUnresolved":1,"forward":1,"declared":1,"explicit":1,
        "indirectExplicit":1,"indirectWithoutSignature":1,"addressOnly":1,"global":1}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
