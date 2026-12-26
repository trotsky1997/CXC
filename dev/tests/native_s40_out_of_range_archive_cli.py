#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Only actual new selected out_of_range RTTI/vtable/index controls, no previous controls repeated."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_stdexcept_archive_cli import elf,members,wrong_name
NAME=b"_ZTSSt12out_of_range"
TYPE=b"_ZTISt12out_of_range"
TABLE=b"_ZTVSt12out_of_range"
def locate(data,name):
    base,sections,names=elf(data)
    idx,_=names[name]
    symtab,=[s for s in sections if s[1]==2]
    at=base+symtab[4]+idx*symtab[9]
    ndx=struct.unpack_from("<H",data,at+6)[0]
    value,size=struct.unpack_from("<QQ",data,at+8)
    return base,sections,names,ndx,value,size
def wrong_type_name(data):
    base,sections,names,ndx,value,size=locate(data,NAME)
    offset=base+sections[ndx][4]+value
    assert data[offset:offset+size]==b"St12out_of_range\0" and size==17
    b=bytearray(data);b[offset+4]=ord("X");return b
def wrong_slot(data,name,relative,old,new):
    base,sections,names,ndx,value,size=locate(data,name)
    assert relative+8<=size
    old_idx,new_idx=names[old][0],names[new][0]
    found=[]
    for section in sections:
        if section[1]==4 and section[7]==ndx:
            for i in range(section[5]//section[9]):
                at=base+section[4]+i*section[9];off,info,add=struct.unpack_from("<QQq",data,at)
                if off==value+relative:
                    assert info==(old_idx<<32|1) and add==0;found.append(at)
    (at,)=found;b=bytearray(data);struct.pack_into("<Q",b,at+8,new_idx<<32|1);return b
def wrong_index(data):
    base,size=members(data)[b"/"];count=struct.unpack_from(">I",data,base)[0]
    start=base+4+count*4;name=b"_ZNSt12out_of_rangeC1EPKc\0"
    assert data[start:base+size].count(name)==1
    off=data.index(name,start,base+size);b=bytearray(data);b[off+len(name)-2]=ord("X");return b
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes()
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
    with tempfile.TemporaryDirectory(prefix=".out-of-range-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink()
        cases=[
            ("wrong-out-of-range-type-name",lambda:wrong_type_name(original),"unexpected stdexcept RTTI type-name bytes"),
            ("wrong-out-of-range-vtable",lambda:wrong_slot(original,TABLE,8,TYPE,b"_ZTISt13runtime_error"),"stdexcept vtable/RTTI pointer slot identity mismatch"),
            ("wrong-out-of-range-base",lambda:wrong_slot(original,TYPE,16,b"_ZTISt11logic_error",b"_ZTISt13runtime_error"),"stdexcept vtable/RTTI pointer slot identity mismatch"),
            ("wrong-out-of-range-index",lambda:wrong_index(original),"stdexcept index/member definition mismatch")]
        for n,(label,change,msg) in enumerate(cases):
            copied.write_bytes(change())
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","archiveBytes":len(original),"actions":events,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
