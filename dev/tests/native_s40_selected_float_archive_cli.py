#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual exact selected float member controls; only isolated SDK archive copies."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
FROM_F=b"_ZN2cx6detail4math9from_bitsIfEET_NS1_6binaryIS3_E4bitsE"
FROM_D=b"_ZN2cx6detail4math9from_bitsIdEET_NS1_6binaryIS3_E4bitsE"
NAN_F=b"_ZN2cx6detail4math9quiet_nanIfEET_NS1_6binaryIS3_E4bitsE"
NAN_D=b"_ZN2cx6detail4math9quiet_nanIdEET_NS1_6binaryIS3_E4bitsE"
def locate(data):
    assert data[:8]==b"!<arch>\n"
    cursor=8;members=[]
    while cursor<len(data):
        name=data[cursor:cursor+16].rstrip();size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==bytes((0x60,10)) and cursor+60+size<=len(data)
        if name!=b"/":members.append((name,cursor+60,size))
        cursor+=60+size+size%2
    assert cursor==len(data) and [m[0] for m in members]==[b"mkdtemp.obj/",b"alloc.obj/",b"strto.obj/",b"float_parse.obj/"]
    _,start,size=members[-1];elf=data[start:start+size]
    assert size==12464 and elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(1,62)
    shoff=struct.unpack_from("<Q",elf,40)[0];ents,num=struct.unpack_from("<HH",elf,58)
    assert ents==64 and num==18 and shoff+ents*num<=size
    sections=[struct.unpack_from("<II4QII2Q",elf,shoff+i*ents) for i in range(num)]
    sym,=[s for s in sections if s[1]==2];strings=sections[sym[6]]
    assert sym[9]==24 and sym[5]//24==30
    symbols={}
    for i in range(1,sym[5]//24):
        row=start+sym[4]+i*24
        name,info,other,section,value,extent=struct.unpack_from("<IBBHQQ",data,row)
        pos=start+strings[4]+name;end=data.index(0,pos,start+strings[4]+strings[5])
        symbols[data[pos:end]]=(i,pos,info,section,value,extent)
    return start,shoff,sections,symbols
def damage(data,kind):
    start,shoff,sections,symbols=locate(data);result=bytearray(data)
    if kind=="group":
        groups=[i for i,s in enumerate(sections) if s[1]==17]
        assert len(groups)==4 and sections[groups[0]][7]==symbols[FROM_F][0]
        struct.pack_into("<I",result,start+shoff+groups[0]*64+44,symbols[FROM_D][0])
    elif kind=="import":
        _,pos,info,section,value,extent=symbols[b"cx_errno_location"]
        assert (info,section,value,extent)==(0x12,0,0,0)
        result[pos+2]=ord("X")
    elif kind=="export":
        _,pos,info,section,value,extent=symbols[b"strtof"]
        assert info==0x12 and section>0 and extent==11
        result[pos+5]=ord("X")
    elif kind=="cross-width":
        target=symbols[NAN_F][3];rel,=[s for s in sections if s[1]==4 and s[7]==target]
        assert rel[5]==24
        row=start+rel[4];off,info,add=struct.unpack_from("<QQq",data,row)
        assert (off,info,add)==(0x13,(symbols[FROM_F][0]<<32)|4,-4)
        struct.pack_into("<Q",result,row+8,(symbols[FROM_D][0]<<32)|4)
    else:raise AssertionError(kind)
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--install-receipt",type=Path,required=True);p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    receipt=json.loads(a.install_receipt.read_text());report=receipt["discovery"]
    assert receipt["accepted"] and report["accepted"] and report["root"]==str(sdk)
    components=report["selectedComponents"];record=report["components"]["freestanding-cstdlib"]
    archive=Path(record["archive"]);original=archive.read_bytes()
    assert archive.is_relative_to(sdk) and record["archiveMembers"]==4 and record["headerFiles"]==3 and len(original)==record["archiveBytes"]
    locate(original)
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);start=time.monotonic();events=[];negatives=[]
    def inspect(label,root,selected,expected):
        executable=root/"bin/cxc";argv=[executable,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve","-s","8192","-o",str(trace),*map(str,argv)],cwd=out,
           env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=120)
        events.append({"label":label,"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(executable)] and q.returncode==expected,(label,q.returncode,q.stderr)
        if expected:
            assert not q.stdout.strip();return q.stderr.decode(errors="replace")
        result=json.loads(q.stdout);assert result["accepted"] and result["selectedComponents"]==(components if selected else ["core"])
        if not selected:
            assert all(result["work"]["cstdlib"+x]==0 for x in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
        return result
    cases=("group","import","export","cross-width")
    with tempfile.TemporaryDirectory(prefix=".float-archive-controls-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed";shutil.copytree(sdk,root,copy_function=os.link)
        copied=root/archive.relative_to(sdk);copied.unlink();copied.write_bytes(damage(original,cases[0]))
        inspect("damaged-default",root,False,0)
        for kind in cases:
            copied.write_bytes(damage(original,kind))
            diagnostic=inspect("wrong-"+kind,root,True,2)
            assert "native freestanding cstdlib archive:" in diagnostic and "float_parse.obj:" in diagnostic,diagnostic
            negatives.append({"kind":kind,"diagnostic":diagnostic})
        copied.write_bytes(original);restored=inspect("restored",root,True,0)
        assert restored["components"]["freestanding-cstdlib"]["archiveBytes"]==len(original)
    assert archive.read_bytes()==original
    result={"scope":"actual-selected-float-archive-controls","retainedInstallReceipt":str(a.install_receipt),
            "actions":events,"negatives":negatives,"originalArchiveUnchanged":True,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
