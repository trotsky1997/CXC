#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual matching selected EH TLS archive controls; isolated copies only."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from collections import Counter
from typing import NamedTuple
from pathlib import Path
from native_s40_selected_process_memory_archive_cli import elf_sections
TOP=b"__cppgm_eh_top"
PATTERNS=(bytes.fromhex("644c8b142500000000"),bytes.fromhex("644c8b1c2500000000"),bytes.fromhex("644c891c2500000000"))
PROVIDERS={"functional":(b"exception.obj",30),"memory":(b"allocation.obj",66),"stdexcept":(b"stdexcept.obj",390)}
# Ungrouped text and the individual COMDAT sections that use the EH slot.
SECTIONS={"functional":(30,[]),"memory":(48,[6,6,6]),"stdexcept":(384,[6])}
R_X86_64_PC32, R_X86_64_PLT32, R_X86_64_TPOFF32 = 2, 4, 23
SHF_GROUP = 0x200


class Evidence(NamedTuple):
    symbol: int
    name: int
    relocation: int
    instruction: int
    ordinary_relocation: int | None
    by_function: Counter
    site_count: int


def exception_functions():
    """The selected ABI emits both complete/base constructors and three destructor variants."""
    counts={}
    for suffix in ("C1EPKc","C2EPKc"):
        counts["_ZN2cx2rt23native_exception_detail13message_owner"+suffix]=6
    for name in ("logic_error","runtime_error","length_error","invalid_argument","out_of_range","overflow_error"):
        prefix="_ZNSt"+str(len(name))+name
        base=name in ("logic_error","runtime_error")
        for constructor in ("C1","C2"):
            for arguments in ("EPKc","ERKS_"):
                counts[prefix+constructor+arguments]=10 if base else 6
            if base:
                counts[prefix+constructor+"EPKcm"]=10
        for destructor in ("D1Ev","D2Ev"):
            counts[prefix+destructor]=12 if base else 6
        counts[prefix+"D0Ev"]=6 if base else 12
    return counts


def locate(data,key):
    member,count=PROVIDERS[key];start,_,sections=elf_sections(data,member)
    (sym_index,sym),=[(i,s) for i,s in enumerate(sections) if s[1]==2];strings=sections[sym[6]]
    assert sym[9]==24 and sym[5]%24==0
    hits=[]
    functions=[]
    for i in range(1,sym[5]//24):
        row=start+sym[4]+i*24
        name,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,row)
        pos=start+strings[4]+name;end=data.index(0,pos,start+strings[4]+strings[5])
        if key=="stdexcept" and info&15==2 and section and size:
            functions.append((section,value,value+size,data[pos:end]))
        if data[pos:end]==TOP:
            assert (info,other,section,value,size)==(0x16,0,0,0,0)
            hits.append((i,row,pos))
    (index,symbol_row,name_pos),=hits
    sites=[]
    by_section=Counter()
    by_function=Counter()
    seen=set()
    ordinary={}
    for section in sections:
        if section[1]!=4:continue
        assert section[6]==sym_index and section[9]==24 and section[5]%24==0
        text=sections[section[7]]
        for j in range(section[5]//24):
            row=start+section[4]+j*24
            offset,info,addend=struct.unpack_from("<QQq",data,row)
            if info&0xffffffff!=R_X86_64_TPOFF32:
                assert info>>32!=index
                if info&0xffffffff==R_X86_64_PLT32:
                    ordinary.setdefault(section[7],row)
                continue
            assert info>>32==index and addend==0 and text[2]&4 and offset>=5 and offset+4<=text[5]
            code=start+text[4]+offset-5
            assert data[code:code+9] in PATTERNS
            assert (section[7],offset) not in seen
            seen.add((section[7],offset))
            by_section[section[7]]+=1
            if key=="stdexcept":
                owners=[name for i,lo,hi,name in functions if i==section[7] and lo<=offset-5 and offset+4<=hi]
                if text[2]&SHF_GROUP:
                    assert sorted(owners)==[b"_ZNSt9bad_allocC1Ev",b"_ZNSt9bad_allocC2Ev"]
                else:
                    owner,=owners
                    by_function[owner.decode("ascii")]+=1
            if not text[2]&SHF_GROUP:
                sites.append((section[7],row,code))
    plain,=[n for i,n in by_section.items() if not sections[i][2]&SHF_GROUP]
    grouped=sorted(n for i,n in by_section.items() if sections[i][2]&SHF_GROUP)
    assert (plain,grouped)==SECTIONS[key] and len(seen)==count,(key,plain,grouped)
    target,row,code=sites[0]
    if key=="stdexcept":
        assert by_function==exception_functions(),by_function
        assert target in ordinary
    return Evidence(symbol_row,name_pos,row,code,ordinary.get(target),by_function,len(seen))


def damage(data,key,kind):
    evidence=locate(data,key)
    symbol,name=evidence.symbol,evidence.name
    row,code,other=evidence.relocation,evidence.instruction,evidence.ordinary_relocation
    result=bytearray(data)
    if kind=="name":result[name+len(TOP)-1]=ord("x")
    elif kind=="type":result[symbol+4]=0x10
    elif kind=="addend":struct.pack_into("<q",result,row+16,1)
    elif kind=="opcode":result[code+2]=0x8d
    elif kind=="relocation-type":struct.pack_into("<I",result,row+8,R_X86_64_PC32)
    elif kind=="relocation-target":struct.pack_into("<I",result,row+12,0) # STN_UNDEF
    # Keep the ELF and archive extents intact. Copy an actual relocation
    # from the same section so the section count check is exercised.
    elif kind=="one-less":result[row:row+24]=data[other:other+24]
    elif kind=="one-more":result[other:other+24]=data[row:row+24]
    else:raise AssertionError(kind)
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--install-receipt",type=Path,required=True);p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    receipt=json.loads(a.install_receipt.read_text());report=receipt["discovery"]
    assert receipt["accepted"] and report["accepted"] and report["root"]==str(sdk)
    components=report["selectedComponents"];originals={};evidence={}
    for key in PROVIDERS:
        record=report["components"]["freestanding-"+key];path=Path(record["archive"])
        content=path.read_bytes();assert path.is_relative_to(sdk) and record["archiveMembers"]==1 and len(content)==record["archiveBytes"]
        evidence[key]=locate(content,key);originals[key]=(path,content)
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
            assert not q.stdout.strip()
            return q.stderr.decode(errors="replace")
        result=json.loads(q.stdout);assert result["accepted"] and result["selectedComponents"]==(components if selected else ["core"])
        if not selected:
            assert all(result["work"][key+x]==0 for key in PROVIDERS for x in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
        return result
    cases=(("functional","name"),("functional","type"),("memory","addend"),("stdexcept","opcode"),
           ("stdexcept","relocation-type"),("stdexcept","relocation-target"),
           ("stdexcept","one-less"),("stdexcept","one-more"))
    with tempfile.TemporaryDirectory(prefix=".eh-tls-controls-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed";shutil.copytree(sdk,root,copy_function=os.link);copies={}
        for key,(path,content) in originals.items():
            copy=root/path.relative_to(sdk);copy.unlink();copy.write_bytes(content);copies[key]=copy
        # All three defective optional archives remain unread by default.
        for key,kind in (cases[0],cases[2],cases[3]):copies[key].write_bytes(damage(originals[key][1],key,kind))
        inspect("all-damaged-default",root,False,0)
        for key,(_,content) in originals.items():copies[key].write_bytes(content)
        for key,kind in cases:
            content=originals[key][1];copies[key].write_bytes(damage(content,key,kind))
            diagnostic=inspect(key+"-"+kind,root,True,2)
            assert "native freestanding "+key+" archive:" in diagnostic and "TLS" in diagnostic.upper(),diagnostic
            if kind in ("one-less","one-more"):
                assert "unexpected stdexcept EH TLS section count" in diagnostic,diagnostic
            negatives.append({"provider":key,"kind":kind,"diagnostic":diagnostic})
            copies[key].write_bytes(content)
        restored=inspect("restored",root,True,0)
        for key,(_,content) in originals.items():assert restored["components"]["freestanding-"+key]["archiveBytes"]==len(content)
    assert all(path.read_bytes()==content for path,content in originals.values())
    result={"scope":"actual-selected-eh-tls-archive-controls","retainedInstallReceipt":str(a.install_receipt),
            "actualTlsSiteCounts":{k:v.site_count for k,v in evidence.items()},"actions":events,"negatives":negatives,
            "stdexceptUngroupedSitesByFunction":evidence["stdexcept"].by_function,
            "originalArchivesUnchanged":True,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
