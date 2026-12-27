#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact additional view substr stdexcept helper/literal/relocation controls."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_stdexcept_archive_cli import elf,members,wrong_name
from native_s40_out_of_range_archive_cli import locate

HELPER=b"_ZN2cx2rt23native_exception_detail30throw_view_substr_out_of_rangeEv"
LITERAL=b"@__strlit__1"
def wrong_literal(data):
    base,sections,names,section,value,size=locate(data,LITERAL)
    assert value==0 and size==42 and sections[section][5]==248
    offset=base+sections[section][4]
    assert data[offset:offset+48]==b"string_view::substr position out of range\0"+bytes(6)
    changed=bytearray(data);changed[offset]=ord("S");return changed

def wrong_relocation(data,target):
    base,sections,names,section,value,size=locate(data,HELPER)
    assert value==0x3f0 and size==62 and sections[section][5]==0x2879
    old_idx=names[b"__cxa_allocate_exception"][0];new_idx=names[b"__cxa_throw"][0]
    found=[]
    for sec in sections:
        if sec[1]==4 and sec[7]==section:
            for i in range(sec[5]//sec[9]):
                at=base+sec[4]+i*sec[9];off,info,add=struct.unpack_from("<QQq",data,at)
                if off==value+0xf:
                    assert info==(old_idx<<32|4) and add==-4
                    found.append(at)
    (at,)=found;changed=bytearray(data)
    if target:struct.pack_into("<Q",changed,at+8,new_idx<<32|4)
    else:struct.pack_into("<q",changed,at+16,-8)
    return changed

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--root",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--retained",type=Path,help="Resume only missing controls using validated prior actual evidence")
    a=p.parse_args();sdk=a.root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    archive=sdk/"sysroot/usr/lib/cxc/freestanding-stdexcept/libcxrt-stdexcept.a"
    assert archive.is_file() and not archive.is_symlink();original=archive.read_bytes()
    assert members(original)[b"stdexcept.obj/"][1]==37088
    events=[];retained_count=0;start=time.monotonic_ns()
    if a.retained:
        prior=json.loads((a.retained/"events.json").read_text())
        assert [(r["label"],r["rc"]) for r in prior]==[("corrupt-unselected",0),("wrong-substr-helper-name",2)]
        default=json.loads((a.retained/"corrupt-unselected.stdout").read_text())
        assert default["accepted"] and default["selectedComponents"]==["core"]
        assert all(default["work"]["stdexcept"+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
        assert "libcxrt-stdexcept.a" not in (a.retained/"corrupt-unselected.trace").read_text()
        assert not (a.retained/"wrong-substr-helper-name.stdout").read_bytes().strip()
        assert "native freestanding stdexcept archive: unexpected stdexcept export" in (a.retained/"wrong-substr-helper-name.stderr").read_text()
        assert "libcxrt-stdexcept.a" in (a.retained/"wrong-substr-helper-name.trace").read_text()
        for r in prior:
            tr=(a.retained/(r["label"]+".trace")).read_text()
            executed=re.findall(r'execve\("([^"]+)"',tr)
            assert len(executed)==1 and executed[0].endswith("/bin/cxc")
            events.append({**r,"retained":True})
        retained_count=len(events)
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
    with tempfile.TemporaryDirectory(prefix=".view-substr-archive-control-",dir=sdk.parent) as tmp:
        clone=Path(tmp)/"sdk";shutil.copytree(sdk,clone,copy_function=os.link)
        copied=clone/archive.relative_to(sdk);copied.unlink()
        cases=[
            ("wrong-substr-helper-name",lambda:wrong_name(original,HELPER,HELPER[:-1]+b"f"),"unexpected stdexcept export"),
            ("wrong-substr-literal",lambda:wrong_literal(original),"unexpected stdexcept substr diagnostic bytes"),
            ("wrong-substr-relocation-target",lambda:wrong_relocation(original,True),"unexpected stdexcept substr helper relocation"),
            ("wrong-substr-relocation-addend",lambda:wrong_relocation(original,False),"unexpected stdexcept substr helper relocation")]
        for n,(label,change,msg) in enumerate(cases):
            if a.retained and n==0:continue
            copied.write_bytes(change())
            if n==0:inspect("corrupt-unselected",clone,False,0)
            inspect(label,clone,True,2,msg)
        copied.write_bytes(original);inspect("restored",clone,True,0)
    assert archive.read_bytes()==original
    result={"status":"accepted","archiveBytes":len(original),"actions":events,"retainedActions":retained_count,"newActions":len(events)-retained_count,"elapsedNs":time.monotonic_ns()-start,"originalUnchanged":True,"fullStrict":False}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
if __name__=="__main__":main()
