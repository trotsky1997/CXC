#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected process/memory archive controls on an isolated real SDK copy."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path

def member(data,wanted):
    assert data[:8]==b"!<arch>\n"
    cursor=8;members=[]
    while cursor<len(data):
        name=data[cursor:cursor+16].rstrip();size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b"\x60\n" and cursor+60+size<=len(data)
        if name!=b"/":members.append((name,cursor+60,size))
        cursor+=60+size+size%2
    expected=[b"platform.obj/", b"physmem.obj/", b"system.obj/", b"loopback.obj/"] if wanted==b"platform.obj" else [wanted+b"/"]
    assert cursor==len(data) and [name for name,_,_ in members]==expected
    return members[0][1:]

def elf_sections(data,wanted):
    start,size=member(data,wanted);elf=data[start:start+size]
    assert elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(1,62)
    shoff=struct.unpack_from("<Q",elf,40)[0];ents,num=struct.unpack_from("<HH",elf,58)
    assert ents==64 and shoff+ents*num<=size
    return start,shoff,[struct.unpack_from("<II4QII2Q",elf,shoff+i*ents) for i in range(num)]

def wrong_process_symbol(data):
    start,_,sections=elf_sections(data,b"process.obj")
    sym,=[s for s in sections if s[1]==2]
    strings=sections[sym[6]];off=start+strings[4];end=off+strings[5]
    name=b"_ZN2cx6native25run_interpreter_componentEPKPKcPKmmS4_mRiRNS0_20ComponentLaunchStageE\x00"
    assert data[off:end].count(name)==1
    index=data.index(name,off,end);damaged=bytearray(data);damaged[index+1]=ord("X")
    return damaged

def wrong_memory_group(data):
    start,shoff,sections=elf_sections(data,b"allocation.obj")
    groups=[i for i,s in enumerate(sections) if s[1]==17];assert len(groups)==10
    damaged=bytearray(data)
    struct.pack_into("<I",damaged,start+shoff+groups[0]*64+44,sections[groups[1]][7])
    return damaged

def wrong_memory_slot(data):
    start,_,sections=elf_sections(data,b"allocation.obj")
    candidates=[s for s in sections if s[1]==4 and sections[s[7]][2]&2 and not sections[s[7]][2]&4 and s[5]==48]
    assert len(candidates)==1 # actual two-relocation std::exception RTTI data
    row=start+candidates[0][4]
    offset,info,addend=struct.unpack_from("<QQq",data,row)
    assert offset==0 and info&0xffffffff==1 and addend==16
    damaged=bytearray(data);struct.pack_into("<q",damaged,row+16,0)
    return damaged

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--prior-inspect",type=Path,required=True,help="Exact current installed process gate combined inspector receipts")
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    prior=a.prior_inspect.resolve(strict=True);evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    command=[str(driver),"sdk","inspect","--root",str(sdk),"--target","linux-x64","--json","--component","freestanding-runtime"]
    trace=(prior/"inspect-combined.trace").read_text()
    assert json.dumps(command) in trace and re.findall(r'execve\("([^"]+)"',trace)==[str(driver)]
    assert int((prior/"inspect-combined.exit").read_text())==0
    accepted=json.loads((prior/"inspect-combined.stdout").read_text());assert accepted["accepted"] and accepted["root"]==str(sdk)
    components=accepted["selectedComponents"];assert components[-2:]==["freestanding-process","freestanding-memory"]
    originals={}
    for key in ("process","memory"):
        selected=accepted["components"]["freestanding-"+key];path=Path(selected["archive"])
        content=path.read_bytes();assert path.is_relative_to(sdk) and len(content)==selected["archiveBytes"] and selected["archiveMembers"]==1
        originals[key]=(path,content)
    assert len([s for s in elf_sections(originals["process"][1],b"process.obj")[2] if s[1]==17])==0
    assert len([s for s in elf_sections(originals["memory"][1],b"allocation.obj")[2] if s[1]==17])==10
    actions=[];start=time.monotonic();env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def inspect(label,root,selected,expect):
        executable=root/"bin/cxc";argv=[executable,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=evidence/(label+".trace");t=time.monotonic()
        proc=subprocess.run([a.strace,"-f","-e","trace=execve","-s","8192","-o",str(trace),*map(str,argv)],cwd=evidence,env=env,capture_output=True,timeout=60)
        for suffix,raw in ((".stdout",proc.stdout),(".stderr",proc.stderr),(".exit",str(proc.returncode).encode())):(evidence/(label+suffix)).write_bytes(raw)
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(executable)]
        actions.append({"label":label,"rc":proc.returncode,"elapsedSeconds":time.monotonic()-t})
        if expect:
            assert proc.returncode==0,proc.stderr;report=json.loads(proc.stdout)
            assert report["selectedComponents"]==(components if selected else ["core"])
            if not selected:
                assert all(report["work"][key+field]==0 for key in ("process","memory") for field in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
            return report
        assert proc.returncode==2 and not proc.stdout.strip(),(label,proc.returncode,proc.stdout,proc.stderr)
        return proc.stderr.decode(errors="replace")
    negatives=[]
    with tempfile.TemporaryDirectory(prefix=".process-memory-archive-control-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed";shutil.copytree(sdk,root,copy_function=os.link)
        copies={}
        for key,(path,content) in originals.items():
            copy=root/path.relative_to(sdk);copy.unlink();copy.write_bytes(content);copies[key]=copy
        for label,key,change,diagnostic in (
            ("wrong-process-export","process",wrong_process_symbol,"unexpected process export"),
            ("wrong-memory-group","memory",wrong_memory_group,"allocation COMDAT"),
            ("wrong-memory-slot","memory",wrong_memory_slot,"allocation vtable/RTTI pointer slot identity mismatch")):
            content=originals[key][1];copies[key].write_bytes(change(content))
            inspect(label+"-default",root,False,True)
            raw=inspect(label,root,True,False)
            assert "native freestanding "+key+" archive:" in raw and diagnostic in raw,raw
            negatives.append({"label":label,"diagnostic":raw})
            copies[key].write_bytes(content)
        restored=inspect("restored",root,True,True)
        assert all(restored["components"]["freestanding-"+key]["archiveBytes"]==len(content) for key,(_,content) in originals.items())
    assert all(path.read_bytes()==content for path,content in originals.values())
    result={"status":"accepted-scoped-archive-controls","fullNativeStrictSelfBootstrapAccepted":False,
            "retainedCombinedReceipt":str(prior/"inspect-combined.stdout"),"actions":actions,"negatives":negatives,
            "originalArchivesUnchanged":True,"elapsedSeconds":time.monotonic()-start}
    (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
