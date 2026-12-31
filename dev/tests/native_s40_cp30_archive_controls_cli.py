#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Only the new physically selected system-error and counted paths archive controls."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
def elf(data,expected,wanted):
    assert data[:8]==b"!<arch>\n"
    cursor=8;rows=[]
    while cursor<len(data):
        assert cursor+60<=len(data)
        name=data[cursor:cursor+16].rstrip();size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b"\x60\n" and 0<size<=len(data)-cursor-60
        if name!=b"/":rows.append((name,cursor+60,size))
        cursor+=60+size+size%2
    assert cursor==len(data) and [r[0] for r in rows]==expected
    _,base,size=next(r for r in rows if r[0]==wanted);image=data[base:base+size]
    assert image[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",image,16)==(1,62)
    shoff=struct.unpack_from("<Q",image,40)[0];ents,num=struct.unpack_from("<HH",image,58);assert ents==64 and shoff+ents*num<=size
    secs=[struct.unpack_from("<II4QII2Q",image,shoff+i*64) for i in range(num)]
    table,=[s for s in secs if s[1]==2];strings=secs[table[6]];names={}
    for i in range(1,table[5]//24):
        row=base+table[4]+24*i;no,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,row)
        pos=base+strings[4]+no;n=data[pos:data.index(0,pos,base+strings[4]+strings[5])]
        if n:assert n not in names;names[n]=(i,pos,info,section,value,size)
    return base,shoff,secs,names
def system_changes(data):
    base,shoff,secs,names=elf(data,[b"syserror.obj/"],b"syserror.obj/")
    name=b"cx_strerror";_,pos,info,index,value,size=names[name];assert info==0x12 and not index and not value and not size
    b=bytearray(data);b[pos+len(name)-1]=ord("X");yield "wrong-import",b,"wrong observed symbol identity/extent"
    groups=[i for i,s in enumerate(secs) if s[1]==17];assert len(groups)==61
    b=bytearray(data);struct.pack_into("<I",b,base+shoff+groups[0]*64+44,secs[groups[1]][7])
    yield "wrong-group",b,"wrong observed group identity/ownership"
    tls=names[b"__cppgm_eh_top"][0];found=[]
    for s in secs:
        if s[1]==4:
            for i in range(s[5]//24):
                at=base+s[4]+24*i;off,ident,add=struct.unpack_from("<QQq",data,at)
                if ident==(tls<<32|23):found.append(at);assert add==0
    assert len(found)==292
    b=bytearray(data);struct.pack_into("<q",b,found[0]+16,1)
    yield "wrong-tls-addend",b,"wrong observed relocation target/type/addend/site"
    _,_,_,idx,value,size=names[b"_ZTSSt12system_error"];pos=base+secs[idx][4]+value
    assert data[pos:pos+size]==b"St12system_error\0"
    b=bytearray(data);b[pos+4]=ord("X");yield "wrong-type-name",b,"wrong observed readonly/initial data bytes"
def path_changes(data):
    members=[b"paths.obj/",b"canonical.obj/",b"directory.obj/",b"pinnedread.obj/"]
    base,_,secs,names=elf(data,members,b"canonical.obj/")
    name=b"cx_fs_canonical";_,pos,info,index,value,size=names[name];assert info==0x12 and index
    b=bytearray(data);b[pos+len(name)-1]=ord("X");yield "wrong-export",b,"wrong observed symbol identity/extent"
    old=names[b"cx_fs_status"][0];new=names[b"cxcrt_deallocate"][0];found=[]
    for s in secs:
        if s[1]==4:
            for i in range(s[5]//24):
                at=base+s[4]+24*i;off,ident,add=struct.unpack_from("<QQq",data,at)
                if ident==(old<<32|4):found.append(at);assert add==-4
    (at,)=found;b=bytearray(data);struct.pack_into("<Q",b,at+8,new<<32|4)
    yield "wrong-cross-member-call",b,"wrong observed relocation target/type/addend/site"
    _,_,_,idx,value,size=names[b"@__constexpr_template__1"];pos=base+secs[idx][4]+value
    assert data[pos:pos+14]==b"/proc/self/fd/" and size==64
    b=bytearray(data);b[pos]=ord("X");yield "wrong-canonical-literal",b,"wrong observed readonly/initial data bytes"
    for field in ("read_symlink","create_link"):
        name=("cx_fs_"+field).encode()
        _,pos,info,index,value,size=names[name]
        assert info==0x12 and index and size
        b=bytearray(data);b[pos+len(name)-1]=ord("X")
        yield "wrong-export-"+field,b,"wrong observed symbol identity/extent"
    _,_,_,exports=elf(data,members,b"paths.obj/")
    for field in ("create_directory","create_directory_mode","remove","rename","copy_file"):
        name=("cx_fs_"+field).encode()
        _,pos,info,index,value,size=exports[name]
        assert info==0x12 and index and size
        b=bytearray(data);b[pos+len(name)-1]=ord("X")
        yield "wrong-export-"+field,b,"wrong observed symbol identity/extent"
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True);p.add_argument("--component",choices=("system-error","fs-paths"),required=True)
    p.add_argument("--resume-from",type=Path)
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    component="freestanding-"+a.component;key="systemError" if a.component=="system-error" else "fsPaths";member_count=1 if a.component=="system-error" else 4
    archive=sdk/("sysroot/usr/lib/cxc/"+component+"/libcxrt-"+a.component+".a")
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
            assert not r.stdout.strip() and ("native freestanding "+a.component+" archive:") in r.stderr.decode() and msg in r.stderr.decode(),(label,r.stderr)
            assert archive.name in tr
        else:
            j=json.loads(r.stdout);assert j["accepted"]
            if selected:
                c=j["components"][component];assert c["archiveMembers"]==member_count and c["archiveBytes"]==len(original)
            else:
                assert j["selectedComponents"]==["core"] and archive.name not in tr
                assert all(j["work"][key+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    retained=[];skip=0
    if a.resume_from:
        prior=a.resume_from.resolve(strict=True)
        retained=json.loads((prior/"events.json").read_text())
        first="wrong-import" if member_count==1 else "wrong-export"
        assert [(x["label"],x["rc"]) for x in retained]==[("corrupt-unselected",0),(first,2)]
        j=json.loads((prior/"corrupt-unselected.stdout").read_text())
        assert j["accepted"] and j["selectedComponents"]==["core"] and archive.name not in (prior/"corrupt-unselected.trace").read_text()
        assert all(j["work"][key+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
        message=(prior/(first+".stderr")).read_text()
        assert not (prior/(first+".stdout")).read_bytes().strip() and ("native freestanding "+a.component+" archive: wrong observed symbol identity/extent") in message
        assert archive.name in (prior/(first+".trace")).read_text()
        skip=1
    with tempfile.TemporaryDirectory(prefix=".cp30-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link);copied=clone/archive.relative_to(sdk);copied.unlink()
        for n,(label,b,msg) in enumerate((system_changes if member_count==1 else path_changes)(original)):
            if n<skip:continue
            copied.write_bytes(b)
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","component":component,"archiveBytes":len(original),"members":member_count,"retainedActualActions":retained,"retainedReceipt":str(a.resume_from) if a.resume_from else None,"actions":events,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
