#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual updated system-error member echo/layout controls only."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_cp30_archive_controls_cli import elf

ROLES=(
 ("real-message",b"_ZN12_GLOBAL__N_112real_messageEi",864,348,0xc,(0x146,0x155),0xe8),
 ("generic-message",b"_ZNK12_GLOBAL__N_121generic_category_impl7messageEi",9408,66,0xb,(0x39,),0xf0),
 ("system-message",b"_ZNK12_GLOBAL__N_120system_category_impl7messageEi",10144,26,0x8,(0x14,),0xf8),
 ("code-message",b"_ZNKSt10error_code7messageEv",2256,197,0xd,(0xba,),0xf0),
 ("condition-message",b"_ZNKSt15error_condition7messageEv",2464,197,0xd,(0xba,),0xf0),
 ("describe",b"_ZNSt12system_error8describeESt10error_codePKcm",3264,559,0xc,(0x210,0x228),0xb0))
def changes(data):
    base,_,secs,names=elf(data,[b"syserror.obj/"],b"syserror.obj/")
    table,=[s for s in secs if s[1]==2]
    si,_,_,idx,value,size=names[ROLES[0][1]]
    assert (si,value,size)==(2,864,348)
    b=bytearray(data);struct.pack_into("<Q",b,base+table[4]+si*24+16,336)
    yield "prior-real-message-extent",b,"wrong observed symbol identity/extent"
    reloc=[]
    for s in secs:
        if s[1]==4 and s[7]==idx:
            for i in range(s[5]//24):
                at=base+s[4]+i*24;off,ident,add=struct.unpack_from("<QQq",data,at)
                if off==892 and ident==(names[b"_ZN12_GLOBAL__N_113errno_restoreC1Ev"][0]<<32|4):
                    assert add==-4;reloc.append(at)
    at,=reloc
    b=bytearray(data);struct.pack_into("<Q",b,at,888)
    yield "prior-shifted-relocation",b,"wrong observed relocation target/type/addend/site"
    for label,name,value,size,save,loads,disp in ROLES:
        _,_,_,idx,v,n=names[name];assert (v,n)==(value,size)
        pos=base+secs[idx][4]+v
        assert data[pos+save:pos+save+4]==bytes((0x48,0x89,0x7d,disp))
        b=bytearray(data);b[pos+save+2]=0x75
        yield label+"-wrong-save",b,"wrong observed system-error result-echo role"
        for i,load in enumerate(loads):
            assert data[pos+load:pos+load+4]==bytes((0x48,0x8b,0x45,disp))
            b=bytearray(data);b[pos+load+2]=0x4d
            yield label+"-wrong-echo-"+str(i+1),b,"wrong observed system-error result-echo role"
        if len(loads)==2:
            branch=loads[0]+4;assert data[pos+branch]==0xeb
            b=bytearray(data);b[pos+branch+1]-=1
            yield label+"-wrong-exit-branch",b,"wrong observed system-error result-echo role"
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--candidate",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True);a=p.parse_args()
    sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-system-error/libcxrt-system-error.a"
    original=archive.read_bytes();candidate=a.candidate.resolve(strict=True).read_bytes()
    base,_,_,_=elf(original,[b"syserror.obj/"],b"syserror.obj/")
    assert len(candidate)==54520 and int(original[base-12:base-2].strip())==len(candidate)
    assert original[base:base+len(candidate)]==candidate
    events=[];start=time.monotonic_ns()
    def inspect(label,root,selected,expected,msg=""):
        exe=root/"bin/cxc";argv=[exe,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if selected:argv+=["--component","freestanding-runtime"]
        trace=out/(label+".trace");t=time.monotonic_ns()
        q=subprocess.run(["strace","-f","-e","trace=execve,openat","-s","8192","-o",str(trace),*map(str,argv)],
                         capture_output=True,timeout=60,env={"LC_ALL":"C","NO_COLOR":"1"})
        events.append({"label":label,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[str(exe)]
        assert q.returncode==expected,(label,q.returncode,q.stderr)
        if expected:
            assert not q.stdout.strip() and ("native freestanding system-error archive: "+msg) in q.stderr.decode(),(label,q.stderr)
            assert archive.name in raw
        else:
            j=json.loads(q.stdout);assert j["accepted"]
            if selected:
                c=j["components"]["freestanding-system-error"];assert c["archiveMembers"]==1 and c["archiveBytes"]==len(original)
            else:
                assert j["selectedComponents"]==["core"] and archive.name not in raw
                assert all(j["work"]["systemError"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
    with tempfile.TemporaryDirectory(prefix=".cp128-echo-archive-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link);copied=clone/archive.relative_to(sdk);copied.unlink()
        for i,(label,b,msg) in enumerate(changes(original)):
            copied.write_bytes(b)
            if i==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original and len(events)==20
    result={"status":"accepted","archiveBytes":len(original),"memberBytes":len(candidate),"members":1,
            "echoRoles":6,"saveControls":6,"echoControls":8,"branchControls":2,"actualActions":events,
            "elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
