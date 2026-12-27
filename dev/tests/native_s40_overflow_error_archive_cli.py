#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Only actual new selected overflow_error ABI/material controls, no previous controls repeated."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_stdexcept_archive_cli import elf,members,wrong_name
from native_s40_out_of_range_archive_cli import locate,wrong_slot
NAME=b"_ZTSSt14overflow_error"
TYPE=b"_ZTISt14overflow_error"
TABLE=b"_ZTVSt14overflow_error"
CTOR=b"_ZNSt14overflow_errorC1EPKc"
def wrong_type_name(data):
    base,sections,names,ndx,value,size=locate(data,NAME)
    offset=base+sections[ndx][4]+value
    assert data[offset:offset+size]==b"St14overflow_error\0" and size==19
    b=bytearray(data);b[offset+4]=ord("X");return b

def wrong_callable(data,extent):
    base,sections,names,ndx,value,size=locate(data,CTOR)
    assert value==0x2910 and size==159 and sections[ndx][5]==0x2d99
    b=bytearray(data)
    if extent:
        table,=[s for s in sections if s[1]==2]
        at=base+table[4]+names[CTOR][0]*table[9]
        struct.pack_into("<Q",b,at+16,158)
    else:
        old=names[b"_ZNSt13runtime_errorC2EPKc"][0]
        wrong=names[b"_ZNSt11logic_errorC2EPKc"][0]
        found=[]
        for sec in sections:
            if sec[1]==4 and sec[7]==ndx:
                for i in range(sec[5]//sec[9]):
                    at=base+sec[4]+i*sec[9];off,info,ad=struct.unpack_from("<QQq",data,at)
                    if off==value+0xd:
                        assert info==(old<<32|4) and ad==-4;found.append(at)
        (at,)=found;struct.pack_into("<Q",b,at+8,wrong<<32|4)
    return b
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes()
    assert members(original)[b"stdexcept.obj/"][1]==41488
    events=[];start=time.monotonic_ns()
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
            assert not r.stdout.strip() and "native freestanding stdexcept archive:" in r.stderr.decode() and msg in r.stderr.decode(),(label,r.stderr)
            assert "libcxrt-stdexcept.a" in tr
        else:
            j=json.loads(r.stdout);assert j["accepted"]
            if selected:
                c=j["components"]["freestanding-stdexcept"]
                assert c["archiveMembers"]==1 and c["archiveBytes"]==len(original)
            else:
                assert j["selectedComponents"]==["core"] and "libcxrt-stdexcept.a" not in tr
                assert all(j["work"]["stdexcept"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    with tempfile.TemporaryDirectory(prefix=".overflow-error-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink()
        cases=[
            ("wrong-overflow-name",lambda:wrong_name(original,CTOR,CTOR[:-1]+b"X"),"unexpected stdexcept export"),
            ("wrong-overflow-type-name",lambda:wrong_type_name(original),"unexpected stdexcept RTTI type-name bytes"),
            ("wrong-overflow-base",lambda:wrong_slot(original,TYPE,16,b"_ZTISt13runtime_error",b"_ZTISt11logic_error"),"stdexcept vtable/RTTI pointer slot identity mismatch"),
            ("wrong-overflow-what",lambda:wrong_slot(original,TABLE,32,b"_ZNKSt13runtime_error4whatEv",b"_ZNKSt11logic_error4whatEv"),"stdexcept vtable/RTTI pointer slot identity mismatch"),
            ("wrong-overflow-callable-target",lambda:wrong_callable(original,False),"unexpected stdexcept overflow_error callable relocation"),
            ("wrong-overflow-callable-extent",lambda:wrong_callable(original,True),"unexpected stdexcept overflow_error callable extent")]
        for n,(label,change,msg) in enumerate(cases):
            copied.write_bytes(change())
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","archiveBytes":len(original),"actions":events,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
