#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact new x87 selected same-member controls; isolated archive copies only."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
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
    assert size==21128 and elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(1,62)
    shoff=struct.unpack_from("<Q",elf,40)[0];ents,num=struct.unpack_from("<HH",elf,58)
    assert ents==64 and num==18 and shoff+ents*num<=size
    sections=[struct.unpack_from("<II4QII2Q",elf,shoff+i*ents) for i in range(num)]
    sym,=[s for s in sections if s[1]==2];strings=sections[sym[6]]
    assert sym[9]==24 and sym[5]//24==68
    symbols={}
    for i in range(1,sym[5]//24):
        row=start+sym[4]+i*24
        name,info,other,section,value,extent=struct.unpack_from("<IBBHQQ",data,row)
        pos=start+strings[4]+name;end=data.index(0,pos,start+strings[4]+strings[5])
        symbols[data[pos:end]]=(i,pos,info,section,value,extent)
    return start,shoff,sections,symbols
def damage(data,kind):
    start,shoff,sections,symbols=locate(data);result=bytearray(data)
    if kind=="name":
        _,pos,info,section,value,extent=symbols[b"strtold"]
        assert (info,section,value,extent)==(0x12,5,0x210,21)
        result[pos+6]=ord("X")
    elif kind=="constant-bytes":
        _,pos,info,section,value,extent=symbols[b"_ZN12_GLOBAL__N_112parse_formatIdE8capacityE"]
        assert (info,section,value,extent)==(1,10,0x2c,4) and sections[section][5]==64
        offset=start+sections[section][4]+value
        assert struct.unpack_from("<I",data,offset)[0]==128
        struct.pack_into("<I",result,offset,129)
    elif kind=="call-target":
        target=symbols[b"_ZN12_GLOBAL__N_15parseIeEET_PKcPPc"][0]
        wrong=symbols[b"_ZN12_GLOBAL__N_15parseIdEET_PKcPPc"][0]
        found=[]
        for s in sections:
            if s[1]==4 and s[7]==5:
                for i in range(s[5]//s[9]):
                    row=start+s[4]+i*s[9];off,info,add=struct.unpack_from("<QQq",data,row)
                    if off==0x219:
                        assert (info,add)==((target<<32)|4,-4);found.append(row)
        (row,)=found;struct.pack_into("<Q",result,row+8,(wrong<<32)|4)
    else:raise AssertionError(kind)
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-cstdlib/libcxrt-cstdlib.a"
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes();locate(original)
    events=[];start=time.monotonic_ns()
    def inspect(label,root,selected,expected,message=""):
        driver=root/"bin/cxc";argv=[driver,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace=execve,openat","-s","8192","-o",str(trace),*map(str,argv)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=120)
        events.append({"label":label,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        tr=trace.read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and q.returncode==expected
        if expected:
            error=q.stderr.decode(errors="replace")
            assert not q.stdout.strip() and "native freestanding cstdlib archive: float_parse.obj:" in error and message in error,(label,error)
            assert "libcxrt-cstdlib.a" in tr
        else:
            r=json.loads(q.stdout);assert r["accepted"]
            if selected:
                record=r["components"]["freestanding-cstdlib"]
                assert record["archiveMembers"]==4 and record["headerFiles"]==4 and record["archiveBytes"]==len(original)
            else:
                assert r["selectedComponents"]==["core"] and "libcxrt-cstdlib.a" not in tr
                assert all(r["work"]["cstdlib"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    cases=(("name","unexpected float parse export"),("constant-bytes","unexpected float parse literal section"),
           ("call-target","unexpected float parse main text relocation closure"))
    with tempfile.TemporaryDirectory(prefix=".x87-archive-controls-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink()
        for n,(kind,msg) in enumerate(cases):
            copied.write_bytes(damage(original,kind))
            if n==0:inspect("damaged-default",clone,False,0)
            inspect("wrong-"+kind,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"scope":"actual-selected-x87-archive-controls","status":"accepted","archiveBytes":len(original),
            "actions":events,"originalArchiveUnchanged":True,"elapsedNs":time.monotonic_ns()-start,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
