#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Only new selected physical RAM provider archive controls; previous platform controls retained."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
def elf(data):
    assert data[:8]==b"!<arch>\n"
    cursor=8;rows=[]
    while cursor<len(data):
        assert cursor+60<=len(data)
        name=data[cursor:cursor+16].rstrip();size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b"\x60\n" and 0<size<=len(data)-cursor-60
        if name!=b"/":rows.append((name,cursor+60,size))
        cursor+=60+size+size%2
    assert cursor==len(data) and [r[0] for r in rows]==[b"platform.obj/",b"physmem.obj/", b"system.obj/", b"loopback.obj/"]
    _,start,size=rows[1];image=data[start:start+size]
    assert image[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",image,16)==(1,62)
    shoff=struct.unpack_from("<Q",image,40)[0];ents,num=struct.unpack_from("<HH",image,58)
    assert ents==64 and shoff+ents*num<=size
    secs=[struct.unpack_from("<II4QII2Q",image,shoff+i*64) for i in range(num)]
    table,=[s for s in secs if s[1]==2];strings=secs[table[6]]
    names={}
    for i in range(1,table[5]//table[9]):
        at=start+table[4]+i*table[9];index,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,at)
        pos=start+strings[4]+index;name=data[pos:data.index(0,pos,start+strings[4]+strings[5])]
        assert name not in names;names[name]=(i,pos,info,section,value,size)
    assert len(names)==3
    return start,secs,names
def changes(data):
    start,secs,names=elf(data)
    name=b"cxcrt_physical_memory_bytes"
    _,pos,info,section,value,size=names[name];assert info==0x12 and value==0 and size==199
    b=bytearray(data);b[pos+len(name)-1]=ord("X")
    yield "wrong-physical-memory-export",b,"unexpected physical memory symbol identity/extent"
    kernel=names[b"_ZN12_GLOBAL__N_16kernelElllllll"][0]
    multiply=names[b"_ZN2cx6native6detailL29checked_physical_memory_bytesEyj"][0]
    rels,=[s for s in secs if s[1]==4];assert rels[7]==section and rels[5]==48
    at=start+rels[4]
    assert struct.unpack_from("<QQq",data,at)==(0xa8,kernel<<32|4,-4)
    b=bytearray(data);struct.pack_into("<Q",b,at+8,multiply<<32|4)
    yield "wrong-physical-memory-local-call",b,"unexpected physical memory local call relocation"
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-platform/libcxrt-platform.a";assert archive.is_file() and not archive.is_symlink()
    original=archive.read_bytes();events=[];start=time.monotonic_ns()
    def inspect(label,root,selected,expected,msg=""):
        exe=root/"bin/cxc";argv=[exe,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic_ns()
        r=subprocess.run(["strace","-f","-e","trace=execve,openat","-s","8192","-o",str(trace),*map(str,argv)],capture_output=True,timeout=60,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"})
        events.append({"label":label,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t})
        (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(exe)]
        assert r.returncode==expected,(label,r.returncode,r.stderr)
        if expected:
            assert not r.stdout.strip() and "native freestanding platform archive:" in r.stderr.decode() and msg in r.stderr.decode(),(label,r.stderr)
            assert "libcxrt-platform.a" in tr
        else:
            j=json.loads(r.stdout);assert j["accepted"]
            if selected:
                c=j["components"]["freestanding-platform"];assert c["archiveMembers"]==4 and c["archiveBytes"]==len(original) and c["headerFiles"]==49
            else:
                assert j["selectedComponents"]==["core"] and "libcxrt-platform.a" not in tr
                assert all(j["work"]["platform"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    with tempfile.TemporaryDirectory(prefix=".physical-memory-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink()
        for n,(label,b,msg) in enumerate(changes(original)):
            copied.write_bytes(b)
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","archiveBytes":len(original),"members":2,"actions":events,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
