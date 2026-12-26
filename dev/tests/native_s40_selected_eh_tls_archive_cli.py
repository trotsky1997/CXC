#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual matching selected EH TLS archive controls; isolated copies only."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_process_memory_archive_cli import elf_sections
TOP=b"__cppgm_eh_top"
PATTERNS=(bytes.fromhex("644c8b142500000000"),bytes.fromhex("644c8b1c2500000000"),bytes.fromhex("644c891c2500000000"))
PROVIDERS={"functional":(b"exception.obj",30),"memory":(b"allocation.obj",66),"stdexcept":(b"stdexcept.obj",294)}
def locate(data,key):
    member,count=PROVIDERS[key];start,_,sections=elf_sections(data,member)
    sym,=[s for s in sections if s[1]==2];strings=sections[sym[6]]
    assert sym[9]==24 and sym[5]%24==0
    hits=[]
    for i in range(1,sym[5]//24):
        row=start+sym[4]+i*24
        name,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,row)
        pos=start+strings[4]+name;end=data.index(0,pos,start+strings[4]+strings[5])
        if data[pos:end]==TOP:
            assert (info,other,section,value,size)==(0x16,0,0,0,0)
            hits.append((i,row,pos))
    (index,symbol_row,name_pos),=hits
    sites=[]
    for section in sections:
        if section[1]!=4:continue
        text=sections[section[7]]
        for j in range(section[5]//24):
            row=start+section[4]+j*24
            offset,info,addend=struct.unpack_from("<QQq",data,row)
            if info&0xffffffff!=23:
                assert info>>32!=index
                continue
            assert info>>32==index and addend==0 and text[2]&4 and offset>=5 and offset+4<=text[5]
            code=start+text[4]+offset-5
            assert data[code:code+9] in PATTERNS
            sites.append((row,code))
    assert len(sites)==count
    return symbol_row,name_pos,sites[0]
def damage(data,key,kind):
    symbol,name,(row,code)=locate(data,key)
    result=bytearray(data)
    if kind=="name":result[name+len(TOP)-1]=ord("x")
    elif kind=="type":result[symbol+4]=0x10
    elif kind=="addend":struct.pack_into("<q",result,row+16,1)
    elif kind=="opcode":result[code+2]=0x8d
    else:raise AssertionError(kind)
    return result
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--install-receipt",type=Path,required=True);p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    receipt=json.loads(a.install_receipt.read_text());report=receipt["discovery"]
    assert receipt["accepted"] and report["accepted"] and report["root"]==str(sdk)
    components=report["selectedComponents"];originals={}
    for key in PROVIDERS:
        record=report["components"]["freestanding-"+key];path=Path(record["archive"])
        content=path.read_bytes();assert path.is_relative_to(sdk) and record["archiveMembers"]==1 and len(content)==record["archiveBytes"]
        locate(content,key);originals[key]=(path,content)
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
    cases=(("functional","name"),("functional","type"),("memory","addend"),("stdexcept","opcode"))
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
            negatives.append({"provider":key,"kind":kind,"diagnostic":diagnostic})
            copies[key].write_bytes(content)
        restored=inspect("restored",root,True,0)
        for key,(_,content) in originals.items():assert restored["components"]["freestanding-"+key]["archiveBytes"]==len(content)
    assert all(path.read_bytes()==content for path,content in originals.values())
    result={"scope":"actual-selected-eh-tls-archive-controls","retainedInstallReceipt":str(a.install_receipt),
            "actualTlsSiteCounts":{k:v[1] for k,v in PROVIDERS.items()},"actions":events,"negatives":negatives,
            "originalArchivesUnchanged":True,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
