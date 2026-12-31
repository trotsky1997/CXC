#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual installed functional/vector component selection and exact exception archive controls."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path

COMPONENTS=["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib",
            "freestanding-output","freestanding-string","freestanding-functional","freestanding-vector",
            "freestanding-platform","freestanding-process","freestanding-memory","freestanding-stdexcept",
            "freestanding-worker","freestanding-system-error","freestanding-fs-paths"]
FUNCTIONAL=("functional","exception","cx/native_functional.hpp","cx/native_exception_base.hpp","cx/copyable_enum_callback.hpp",
            "cx/inline_object_slot.hpp","cx/functional_core.hpp","cx/floating_hash_core.hpp","cx/scalar_hash_core.hpp","cx/text_hash_core.hpp")
VECTOR=("vector","random","cx/random_engines.hpp","cx/vector.hpp","cx/native_vector.hpp","cx/native_vector_bool.hpp")

def actual_member(data):
    assert data[:8]==b"!<arch>\n"
    cursor=8;members=[]
    while cursor<len(data):
        name=data[cursor:cursor+16].rstrip(); size=int(data[cursor+48:cursor+58].strip())
        assert data[cursor+58:cursor+60]==b"`\n" and size>=0 and cursor+60+size<=len(data)
        if name!=b"/":members.append((name,cursor+60,size))
        cursor+=60+size+size%2
    assert cursor==len(data) and len(members)==1 and members[0][0]==b"exception.obj/"
    return members[0][1:]

def section_tables(data):
    start,size=actual_member(data)
    elf=data[start:start+size]
    assert elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(1,62)
    shoff=struct.unpack_from("<Q",elf,40)[0];ents,num=struct.unpack_from("<HH",elf,58)
    assert ents==64 and shoff+ents*num<=len(elf)
    sections=[struct.unpack_from("<II4QII2Q",elf,shoff+i*ents) for i in range(num)]
    return start,shoff,sections

def wrong_group(data):
    start,shoff,sections=section_tables(data)
    groups=[i for i,s in enumerate(sections) if s[1]==17]
    assert len(groups)==4
    # Replace one actual group's signature index with another actual RTTI
    # signature; no code execution and no mutation of the shared install.
    damaged=bytearray(data)
    struct.pack_into("<I",damaged,start+shoff+groups[0]*64+44,sections[groups[1]][7])
    assert damaged!=data
    return damaged

def wrong_import(data):
    start,_,sections=section_tables(data)
    syms=[s for s in sections if s[1]==2]
    assert len(syms)==1
    strings=sections[syms[0][6]]
    off=start+strings[4];end=off+strings[5]
    old=b"__cppgm_eh_top\x00";new=b"__cppgm_eh_bad\x00"
    assert len(old)==len(new) and data[off:end].count(old)==1
    damaged=bytearray(data);index=data.index(old,off,end);damaged[index:index+len(old)]=new
    return damaged

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--resume-default",type=Path,help="Exact same installed SDK default inspection raw receipt directory")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    actions=[];start=time.monotonic()
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def run(label,root,component,accepted):
        executable=root/"bin/cxc"
        argv=[executable,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
        if component:argv+=["--component",component]
        trace=evidence/(label+".trace");t=time.monotonic()
        r=subprocess.run([a.strace,"-f","-e","trace=execve","-s","8192","-o",str(trace),*map(str,argv)],
                         cwd=evidence,env=env,capture_output=True,timeout=60)
        (evidence/(label+".stdout")).write_bytes(r.stdout);(evidence/(label+".stderr")).write_bytes(r.stderr)
        (evidence/(label+".exit")).write_text(str(r.returncode))
        assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[str(executable)]
        actions.append({"label":label,"rc":r.returncode,"elapsedSeconds":time.monotonic()-t})
        if accepted:
            assert r.returncode==0,r.stderr
            return json.loads(r.stdout)
        assert r.returncode!=0 and not r.stdout.strip(),(label,r.stdout,r.stderr)
        assert b"native freestanding functional archive:" in r.stderr,(label,r.stderr)
        return r.stderr.decode(errors="replace")
    def unselected(report,expected):
        assert report["selectedComponents"]==expected
        assert "freestanding-functional" not in report["components"] and "freestanding-vector" not in report["components"]
        assert all(report["work"][k]==0 for k in ("functionalHeaderFiles","functionalHeaderBytes",
            "functionalArchiveBytes","functionalArchiveMembers","vectorHeaderFiles","vectorHeaderBytes"))
    retained=[]
    if a.resume_default:
        prior=a.resume_default.resolve(strict=True);label="inspect-default"
        for suffix in (".stdout",".stderr",".exit",".trace"):
            shutil.copyfile(prior/(label+suffix),evidence/("retained-default"+suffix))
        trace=(prior/(label+".trace")).read_text()
        assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)]
        command=[str(driver),"sdk","inspect","--root",str(sdk),"--target","linux-x64","--json"]
        assert json.dumps(command) in trace and int((prior/(label+".exit")).read_text())==0
        report=json.loads((prior/(label+".stdout")).read_text())
        assert report["accepted"] and report["root"]==str(sdk)
        unselected(report,["core"])
        retained.append(str(prior/(label+".stdout")))
    else:
        unselected(run("default",sdk,None,True),["core"])
    unselected(run("headers",sdk,"freestanding-headers",True),["core","freestanding-headers"])
    report=run("combined",sdk,"freestanding-runtime",True)
    assert report["selectedComponents"]==COMPONENTS
    work=report["work"]
    for key,names,scope,kind in (("functional",FUNCTIONAL,"native-owning-functional-v2","native-freestanding-functional-runtime"),
                                  ("vector",VECTOR,"native-finite-vector-v1","native-freestanding-finite-vector-headers")):
        comp=report["components"]["freestanding-"+key];inc=Path(comp["includePath"])
        files=[inc/name for name in names]
        assert comp["available"] and comp["scope"]==scope and comp["kind"]==kind
        assert all(f.is_file() and f.is_relative_to(sdk) for f in files)
        assert comp["headerFiles"]==work[key+"HeaderFiles"]==len(names)
        assert comp["headerExtentBytes"]==sum(f.stat().st_size for f in files)
        assert work[key+"HeaderBytes"]==0
    assert "archive" not in report["components"]["freestanding-vector"]
    comp=report["components"]["freestanding-functional"]
    archive=Path(comp["archive"]);original=archive.read_bytes()
    assert archive.is_relative_to(sdk) and len(original)==comp["archiveBytes"]==work["functionalArchiveBytes"]
    assert comp["archiveMembers"]==work["functionalArchiveMembers"]==1
    member_start,member_size=actual_member(original)
    _,_,sections=section_tables(original);assert sum(s[1]==17 for s in sections)==4
    negatives=[]
    with tempfile.TemporaryDirectory(prefix=".functional-archive-control-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed"
        # Preserve actual shared immutable material with same-device hard
        # links. The selected archive alone is replaced in this own copy.
        shutil.copytree(sdk,root,copy_function=os.link)
        selected_archive=root/archive.relative_to(sdk)
        selected_archive.unlink()
        for label,change in (("wrong-group",wrong_group),("wrong-import",wrong_import)):
            selected_archive.write_bytes(change(original))
            unselected(run(label+"-default",root,None,True),["core"])
            diagnostic=run(label,root,"freestanding-runtime",False)
            negatives.append({"label":label,"diagnostic":diagnostic})
        selected_archive.write_bytes(original)
        restored=run("restored",root,"freestanding-runtime",True)
        assert restored["selectedComponents"]==COMPONENTS
        assert restored["components"]["freestanding-functional"]["archiveBytes"]==len(original)
    assert archive.read_bytes()==original
    result={"status":"accepted-scoped-selected-components","fullNativeStrictSelfBootstrapAccepted":False,
            "selectedFunctional":comp,"selectedVector":report["components"]["freestanding-vector"],
            "actualMemberBytes":member_size,"actualArchiveBytes":len(original),"actualGroupCount":4,
            "negatives":negatives,"originalArchiveUnchanged":True,"actions":actions,"retainedDefaultReceipts":retained,
            "elapsedSeconds":time.monotonic()-start}
    (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0

if __name__=="__main__":raise SystemExit(main())
