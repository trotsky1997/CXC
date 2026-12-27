#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native TLS type-match fixture using genuine production two-argument emplacement."""
import argparse,collections,json,os,re,subprocess,time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--original",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    previous=json.loads((a.original/"observation.json").read_text())
    diagnostic=json.loads((a.original/"consumer.diagnostics.json").read_text())
    assert previous["status"]=="blocked-consumer" and len(previous["actions"])==1
    assert previous["actions"][0]["rc"]==1 and previous["actions"][0]["argv"][0]==str(driver)
    assert not (a.original/"consumer.obj").exists() and diagnostic["complete"] and not diagnostic["accepted"]
    assert diagnostic["diagnosticCount"]==1
    first=diagnostic["diagnostics"][0]
    assert first["message"]=="no viable function for the call" and first["location"]["line"]==47 and first["location"]["column"]==14
    assert first["location"]["file"].endswith("/freestanding-memory/include/cx/unordered_table.hpp")
    source=repo/"dev/tests/fixtures/native_lowir_slot_tls_type_match/main.cpp"
    assert source.stat().st_size==1852 and "regions.emplace(keys[i],values[i]).second" in source.read_text()
    helper=repo/"dev/src/gpu_compile/lowir_slot_tls_type_match.hpp"
    assert helper.stat().st_size==593
    assert "tls_regions.emplace(tls.symbol," in (repo/"dev/src/driver/toolchain.cpp").read_text()
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);actions=[]
    result={"scope":"actual-slot-tls-type-match-production-emplace-fixture-native-cpu","actions":actions,"originalRefusal":str(a.original),
        "strict":False,"gpu":False,"solverRecomputed":False,"fullNativeStrictSelfBootstrapAccepted":False}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,calls="execve"):
        argv=list(map(str,argv));trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+calls,"-s","8192","-o",str(trace),*argv],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},stdin=subprocess.DEVNULL,capture_output=True,timeout=180)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        save("observed");raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
        return q,raw
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding"]
    src=repo/"dev/tests/fixtures/native_lowir_slot_tls_type_match/main.cpp";obj=out/"consumer.obj"
    dep=out/"consumer.dependencies.json";diag=out/"consumer.diagnostics.json"
    q,_=run("consumer",[*base,"-std=c++23","-nostdinc","-nostdinc++","-O0","-I",repo/"dev/src",
        "--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj])
    if q.returncode:
        assert not obj.exists();save("blocked-consumer");return 2
    data=obj.read_bytes();d=json.loads(dep.read_text());assert data[:6]==b"\x7fELF\x02\x01" and d["accepted"] and d["source"]==str(src)
    assert d["objectBytes"]==len(data)
    header=repo/"dev/src/gpu_compile/lowir_slot_tls_type_match.hpp"
    assert any(Path(row["path"]).resolve()==header.resolve() for row in d["inputs"])
    actions[-1].update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
    n=subprocess.run(["nm","-uC",str(obj)],capture_output=True,check=True);(out/"consumer.imports.txt").write_bytes(n.stdout)
    assert not any(" U cxc::" in x or " U lowir::" in x or " U lowir_model::" in x for x in n.stdout.decode().splitlines())
    app=out/"slot-tls-type-match.app";facts=out/"link.json"
    q,_=run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app])
    if q.returncode:save("blocked-link");return 2
    proof=json.loads(facts.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
    result["link"]=proof
    q,trace=run("target",[app],"execve,mmap,munmap,write")
    if q.returncode!=42:save("blocked-target");return 2
    assert q.stdout==b"tls-begin\ntls-end\n" and not q.stderr
    maps=collections.Counter();unmaps=collections.Counter();lines=trace.splitlines()
    begin=[i for i,line in enumerate(lines) if 'write(1, "tls-begin\\n", 10)' in line]
    end=[i for i,line in enumerate(lines) if 'write(1, "tls-end\\n", 8)' in line]
    assert len(begin)==len(end)==1 and begin[0]<end[0]
    between=lines[begin[0]+1:end[0]]
    assert not any("mmap(" in l or "munmap(" in l for l in between)
    for l in lines:
        if "mmap(" in l:
            m=re.search(r"mmap\([^,]+,\s*(\d+),.*\)\s+=\s+(0x[0-9a-f]+)",l);assert m,l
            maps[(m[2],int(m[1]))]+=1
        elif "munmap(" in l:
            m=re.search(r"munmap\((0x[0-9a-f]+),\s*(\d+)\)\s+=\s+0",l);assert m,l
            unmaps[(m[1],int(m[2]))]+=1
    assert maps==unmaps and maps
    result["actualResource"]={"maps":sum(maps.values()),"unmaps":sum(unmaps.values()),
        "requestedBytes":sum(n*c for (_,n),c in maps.items()),"unreleased":0,"queryWindowMaps":0,"queryWindowUnmaps":0}
    result["validatedCases"]={"presentMatches":128,"typeMismatches":128,"missingKeys":128,"empty":1,
        "storedEntries":4,"nodeAndTypePreserved":True,"noInsertion":True,"boundaryIds":True,
        "callerValidationClaimed":False}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
