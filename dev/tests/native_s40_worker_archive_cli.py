#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Selected worker exact archive isolated corruption/default/restore controls."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
def elf_sections(data,wanted):
    # This archive has exactly four real ordered members. The historical
    # process/memory control reader intentionally admits only one.
    assert data[:8]==b"!<arch>\n"
    cursor=8;members=[]
    while cursor<len(data):
        assert cursor+60<=len(data)
        name=data[cursor:cursor+16].rstrip();size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b"\x60\n" and 0<size<=len(data)-cursor-60
        if name!=b"/":members.append((name,cursor+60,size))
        cursor+=60+size+size%2
    assert cursor==len(data) and [m[0] for m in members]==[b"worker.obj/",b"tls.obj/",b"condition.obj/",b"timer.obj/"]
    start,size=next((pos,n) for name,pos,n in members if name==wanted+b"/")
    elf=data[start:start+size]
    assert elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(1,62)
    shoff=struct.unpack_from("<Q",elf,40)[0];ents,num=struct.unpack_from("<HH",elf,58)
    assert ents==64 and shoff+ents*num<=size
    return start,shoff,[struct.unpack_from("<II4QII2Q",elf,shoff+i*ents) for i in range(num)]
def sym(data,member,wanted):
    start,_,secs=elf_sections(data,member)
    table,=[s for s in secs if s[1]==2];strings=secs[table[6]]
    matches=[]
    for i in range(1,table[5]//24):
        at=start+table[4]+i*24
        name,info,other,index,value,size=struct.unpack_from("<IBBHQQ",data,at)
        pos=start+strings[4]+name
        if data[pos:data.index(0,pos,start+strings[4]+strings[5])]==wanted:
            matches.append((i,at,pos,info,index,value,size,start,secs))
    return matches[0] if len(matches)==1 else (_ for _ in ()).throw(ValueError("nonunique actual symbol"))
def changes(data):
    i,at,pos,info,index,value,size,start,secs=sym(data,b"worker.obj",b"__cppgm_eh_payload")
    assert info==0x16 and not index and not value and not size
    b=bytearray(data);b[pos+len(b"__cppgm_eh_payload")-1]=ord("X")
    yield "wrong-payload",b,"unexpected symbol identity/type/extent"
    rels=[s for s in secs if s[1]==4];assert len(rels)==1
    found=[]
    for j in range(rels[0][5]//24):
        loc=start+rels[0][4]+24*j
        offset,ident,add=struct.unpack_from("<QQq",data,loc)
        if ident==(i<<32|23):found.append((loc,offset,add))
    (loc,offset,add),=found;assert offset==0xb7 and add==0
    b=bytearray(data);struct.pack_into("<q",b,loc+16,1)
    yield "wrong-tls-addend",b,"unexpected worker relocation identity/type/addend/site"
    text=secs[rels[0][7]];site=start+text[4]+offset
    assert data[site-5:site+4]==b"\x64\x4c\x8b\x04\x25\0\0\0\0"
    b=bytearray(data);b[site-3]=0x89
    yield "wrong-payload-opcode",b,"unexpected worker EH payload encoding"
    _,_,_,info,index,value,size,start,secs=sym(data,b"tls.obj",b"_ZN2cx6native10thread_abi14storage_offsetE")
    assert info==0x21 and value==0 and size==4
    sec=secs[index];pos=start+sec[4]
    assert data[pos:pos+4]==b"\x08\0\0\0"
    b=bytearray(data);b[pos]=9
    yield "wrong-control-offset",b,"unexpected immutable control offset bytes"
    _,_,_,info,index,value,size,start,secs=sym(data,b"timer.obj",b"_ZN2cx6detail12_GLOBAL__N_17billionE")
    assert info==1 and value==0 and size==8
    pos=start+secs[index][4]
    assert struct.unpack_from("<Q",data,pos)==(1000000000,)
    b=bytearray(data);b[pos]=1
    yield "wrong-timer-scale",b,"unexpected monotonic timer scale"
    _,_,_,info,index,value,size,start,secs=sym(data,b"condition.obj",b"_ZN2cx6detail12_GLOBAL__N_15gatesE")
    assert info==1 and value==0 and size==2048 and secs[index][8]==64
    _,shoff,_=elf_sections(data,b"condition.obj")
    b=bytearray(data);struct.pack_into("<Q",b,start+shoff+64*index+48,32)
    yield "wrong-wait-gates",b,"unexpected wait gate storage"
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--install-receipt",type=Path,required=True);p.add_argument("--strace",default="strace")
    a=p.parse_args();sdk=a.compiler.resolve().parent.parent;archive=sdk/"sysroot/usr/lib/cxc/freestanding-worker/libcxrt-worker.a"
    original=archive.read_bytes();receipt=json.loads(a.install_receipt.read_text());components=receipt["discovery"]["selectedComponents"]
    assert components[-3:]==["freestanding-worker","freestanding-system-error","freestanding-fs-paths"]
    assert receipt["workerHeaderFiles"]==17 and receipt["workerArchiveMembers"]==4
    assert receipt["workerArchiveBytes"]==len(original)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic();events=[]
    def probe(label,root,selected,expected):
        exe=root/"bin/cxc";argv=[exe,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*map(str,argv)],
          cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=120)
        events.append({"label":label,"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(exe)] and q.returncode==expected,(label,q.returncode,q.stderr)
        if expected:
            assert not q.stdout.strip();return q.stderr.decode(errors="replace")
        result=json.loads(q.stdout);assert result["accepted"] and result["selectedComponents"]==(components if selected else ["core"])
        if not selected:
            assert all(result["work"]["worker"+x]==0 for x in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
            assert "freestanding-worker" not in result["components"]
        else:
            assert result["work"]["workerHeaderFiles"]==17 and result["work"]["workerArchiveMembers"]==4
            assert result["components"]["freestanding-worker"]["scope"]=="native-joinable-worker-v4"
        return result
    with tempfile.TemporaryDirectory(prefix=".worker-controls-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed";shutil.copytree(sdk,root,copy_function=os.link)
        target=root/archive.relative_to(sdk);target.unlink()
        for n,(label,b,want) in enumerate(changes(original)):
            target.write_bytes(b)
            if n==0:probe("unselected-default",root,False,0)
            err=probe(label,root,True,2)
            assert want in err,(label,err)
        target.write_bytes(original);probe("restored",root,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","elapsedSeconds":time.monotonic()-start,"archiveBytes":len(original),"members":2,
            "actions":events,"originalUnchanged":True,"runtimeStrictProof":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
