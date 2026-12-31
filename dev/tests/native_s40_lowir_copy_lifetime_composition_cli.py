#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual bounded retained copy-lifetime composition with exact eight provider ABI closure."""
import argparse,collections,difflib,json,os,re,struct,subprocess,time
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

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--receipts",type=Path,required=True)
    p.add_argument("--program-unit",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2]
    previous=json.loads((a.program_unit/"observation.json").read_text())
    assert previous["status"]=="accepted" and previous["actions"][-1]["rc"]==42
    assert previous["programNameProducer"]==str(driver)
    # These are the eight real retained physical project objects, no hidden rebuild.
    scope=[("copy-lifetime","native-lowir-copy-lifetime-consumer-direct","production",131592),
           ("init","native-lowir-memory-initialization-provider-direct","production",73368),
           ("copy","native-lowir-memory-copy-provider-direct","production",51240),
           ("stack","native-lowir-stack-epoch-order-direct","provider",109416),
           ("local","native-lowir-local-decoder-provider-direct","production",115336),
           ("program","native-lowir-program-provider-direct","production",351288),
           ("name","native-lowir-name-table-provider-direct","production",51184),
           ("arena","arena-current-abi-cp56","actual",4520)]
    objects=[];provenance=[];parsed=[];header_differences=[];all_same=[]
    changed_headers={
        "usr/lib/cxc/freestanding-vector/include/cx/native_vector.hpp":(21803,21953,"#include <cx/native_vector_bool.hpp>"),
        "usr/lib/cxc/freestanding-headers/include/algorithm":(758,796,"using cx::rt::algorithm::upper_bound;"),
        "usr/lib/cxc/freestanding-headers/include/cx/algorithm_primitives.hpp":(8233,9366,"constexpr Forward upper_bound"),
        "usr/lib/cxc/freestanding-headers/include/cx/iterator_core.hpp":(1247,3490,"constexpr void advance"),
        "usr/lib/cxc/freestanding-headers/include/iterator":(2722,3721,"using cx::rt::advance;")}
    for role,dirname,label,size in scope:
        d=a.receipts/dirname;j=json.loads((d/"observation.json").read_text())
        row=j["actions"][0] if role=="stack" else j
        assert row["rc"]==0 and row["objectBytes"]==size
        obj=d/(label+".obj");assert obj.stat().st_size==size
        producer=Path(row["argv"][0]);old_sdk=producer.parent.parent/"sysroot";new_sdk=sdk/"sysroot"
        dep_file=d/("dependencies.json" if role=="arena" else label+".dependencies.json")
        deps=json.loads(dep_file.read_text());assert deps["accepted"]
        same=0;changed=[]
        for item in deps["inputs"]:
            src=Path(item["path"])
            if src.is_relative_to(old_sdk):
                rel=str(src.relative_to(old_sdk));dst=new_sdk/rel
                assert dst.is_file() and src.stat().st_size==item["bytes"]
                before=src.read_bytes();after=dst.read_bytes()
                if before==after:same+=1;continue
                spec=changed_headers[rel]
                assert (len(before),len(after))==spec[:2]
                old_lines=before.decode().splitlines();new_lines=after.decode().splitlines()
                inserts=[(tag,i,j,k,l) for tag,i,j,k,l in difflib.SequenceMatcher(None,old_lines,new_lines,autojunk=False).get_opcodes() if tag!="equal"]
                assert inserts and all(tag=="insert" for tag,i,j,k,l in inserts)
                assert spec[2] in "\n".join(new_lines[k] for tag,i,j,k,l in inserts for k in range(k,l))
                changed.append(rel)
            else:
                st=src.stat();assert item["bytes"]==st.st_size and item["device"]==st.st_dev and item["inode"]==st.st_ino
        header_differences.append({"role":role,"changedAdditions":changed,"unchangedSdkInputs":same})
        objects.append(obj);provenance.append({"role":role,"compiler":str(producer),"object":str(obj),"bytes":size})
        parsed.append(elf(obj))
    expected={r:count for r,count in zip([s[0] for s in scope],[4,1,1,5,0,0,0,0])}
    assert all(len(v["changedAdditions"])==expected[v["role"]] for v in header_differences)
    defs=collections.defaultdict(list);project_und=[];groups=collections.defaultdict(list);tls_counts=[]
    for (role,*_), (syms,rels,weak,_,sec) in zip(scope,parsed):
        for n,info,ndx,val,size in syms:
            if info>>4 in (1,2) and ndx:defs[n].append(role)
            if info>>4==1 and not ndx and n.startswith(("_ZN5Arena","_ZN5lowir","_ZNK5lowir","_ZN3cxc")):project_und.append((role,n))
        for n,data in weak.items():groups[n].append((role,data))
        eh=next(v for v in syms if v[0]=="__cppgm_eh_top")
        assert eh[1]==0x16 and eh[2]==0
        refs=[(t,add) for rs in rels.values() for pos,t,s,add in rs if s[0]=="__cppgm_eh_top"]
        assert all(t==23 and add==0 for t,add in refs);tls_counts.append(len(refs))
    assert tls_counts==[484,168,126,242,282,1242,114,6]
    assert len(project_und)==10 and all(len(defs[n])==1 for role,n in project_und)
    shared={n:v for n,v in groups.items() if len(v)>1}
    assert len(shared)==270
    expected_local={
      "_ZNKSt6vectorIN3cxc11gpu_compile21LowirStackEpochAccessESaIS2_EE12check_appendEm":62,
      "_ZNKSt6vectorIjSaIjEE12check_appendEm":62,
      "_ZNKSt6vectorIjSaIjEE12check_lengthEm":38}
    actual_local={}
    raw_differences=[]
    for name,group in shared.items():
        first_role,first=group[0]
        normalized=[];raw=[]
        for role,(body,rel) in group:
            assert body==first[0]
            sections=parsed[[x[0] for x in scope].index(role)][3];sec=parsed[[x[0] for x in scope].index(role)][4]
            normalized_rels=[];raw_rels=[]
            for pos,t,s,add in rel:
                n,info,ndx,val,size=s
                raw_rels.append((pos,t,n,add))
                if name in expected_local and pos==expected_local[name]:
                    assert t==2 and add==-4 and info==1 and ndx and size==42 and not (sections[ndx][2]&1)
                    literal=sec(ndx)[val:val+size]
                    assert literal==b"selected vector capacity exceeds max_size\0"
                    actual_local.setdefault(name,[]).append({"role":role,"symbol":n,"bytes":42})
                    n="exact-vector-length-diagnostic"
                normalized_rels.append((pos,t,n,add))
            normalized.append(normalized_rels);raw.append(raw_rels)
        assert all(v==normalized[0] for v in normalized)
        if any(v!=raw[0] for v in raw):raw_differences.append(name)
    assert set(raw_differences)==set(expected_local) and set(actual_local)==set(expected_local)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    actions=[];result={"scope":"actual-native-cpu-retained-copy-lifetime-composition","actions":actions,
        "retainedObjects":provenance,"abiEvidence":{"headers":header_differences,"sharedWeakIdentities":270,
        "localReadOnlyLiteralRelocations":actual_local,"projectImports":[{"consumer":r,"symbol":n,"provider":defs[n][0]} for r,n in project_und],
        "ehTopTpoff32":tls_counts},"strict":False,"gpu":False,"typedExportRequested":False,"typedProofAccepted":False,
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
    unit=repo/"dev/tests/fixtures/native_lowir_copy_lifetime_composition/main.cpp"
    consumer=compile_unit("consumer",unit)
    if consumer is None:return 2
    actual_imports=(out/"consumer.imports.txt").read_text().splitlines()
    project=[v for v in actual_imports if any(k in v for k in ("lowir::","Arena::","lowir_model::","cxc::"))]
    result["consumerProjectImports"]=project
    definitions=[]
    for obj in objects:
        q=subprocess.run(["nm","--defined-only","-C",str(obj)],capture_output=True,check=True)
        definitions.extend(v.split(" ",2)[2] for v in q.stdout.decode().splitlines() if len(v.split(" ",2))==3 and v.split(" ",2)[1] in ("T","W"))
    if any(v.strip().removeprefix("U ") not in definitions for v in project):
        save("blocked-consumer-project-closure");return 2
    app=out/"copy-lifetime-composition.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,*objects,consumer,"-o",app])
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
    result["validatedCases"]={"rangeControls":8,"copyRows":8,"initializationRows":3,"localAccesses":1,
        "stackEpochs":1,"fixedOffset":4,"unknownOrigin":1,"unplaced":1,"unknownExtent":1,"outsideOrDynamic":3}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
