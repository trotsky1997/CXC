#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exact actual installed platform callable/path-literal controls, isolated SDK copy."""
import argparse,json,os,re,shutil,struct,subprocess,tempfile,time
from pathlib import Path
from native_s40_selected_process_memory_archive_cli import elf_sections
LITERALS={b"@__strlit__1":b"./\0",b"@__constexpr_template__1":b".cxc-output-\0",
          b"@__constexpr_template__2":b"/payload\0",b"@__strlit__2":b"/proc/self/exe\0"}
EXPORT=b"_ZN2cx6native21publish_staged_outputEPKcmS2_m"
STACK_EXPORT=b"_ZN2cx6native21read_stack_soft_limitERy"
CLOCK_EXPORT=b"_ZN2cx6native17read_monotonic_nsERy"
REALTIME_EXPORT=b"_ZN2cx6native21read_realtime_secondsERx"
RSS_EXPORT=b"_ZN2cx6native17read_peak_rss_kibERy"
OUTPUT_API_EXPORT=b"_ZN2cx6native12output_writeERNS0_12OutputStreamEPKcm"
def locate(data,wanted,member=b"platform.obj"):
    start,_,sections=elf_sections(data,member)
    symbols,=[s for s in sections if s[1]==2];strings=sections[symbols[6]]
    assert symbols[9]==24 and symbols[5]%24==0
    matches=[]
    for i in range(1,symbols[5]//24):
        name,info,other,section,value,size=struct.unpack_from("<IBBHQQ",data,start+symbols[4]+i*24)
        off=start+strings[4]+name;end=data.index(0,off,start+strings[4]+strings[5])
        if data[off:end]==wanted:matches.append((off,info,other,section,value,size))
    (off,info,other,section,value,size),=matches
    sec=sections[section]
    assert value+size<=sec[5]
    return off,info,other,sec,start+sec[4]+value,size
def wrong_literal(data,name,expected):
    _,info,_,sec,pos,size=locate(data,name)
    assert info==1 and sec[2]&2 and not sec[2]&5 and size==len(expected) and data[pos:pos+size]==expected
    changed=bytearray(data);changed[pos]=ord("X")
    return changed
def wrong_identity(data):
    name=b"@__constexpr_template__1";off,info,_,_,_,_=locate(data,name)
    assert info==1
    changed=bytearray(data);changed[off+len(name)-1]=ord("9");return changed
def wrong_export(data,name=EXPORT,member=b"platform.obj"):
    off,info,_,_,_,_=locate(data,name,member)
    assert info==0x12
    changed=bytearray(data);changed[off+1]=ord("X");return changed
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--install-receipt",type=Path,required=True);p.add_argument("--strace",default="strace")
    one=p.add_mutually_exclusive_group()
    one.add_argument("--stack-only",action="store_true",help="only CP21 callable control; do not repeat CP19 controls")
    one.add_argument("--clock-only",action="store_true",help="only CP24 callable control; do not repeat CP19/CP21 controls")
    one.add_argument("--realtime-only",action="store_true",help="only CP25 callable control; do not repeat prior controls")
    one.add_argument("--rss-only",action="store_true",help="only CP26 peak RSS callable control; do not repeat prior controls")
    one.add_argument("--output-api-only",action="store_true",help="only CP26 new opaque output callable control")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    accepted=json.loads(a.install_receipt.read_text());discovery=accepted["discovery"]
    assert accepted["accepted"] and discovery["accepted"] and discovery["root"]==str(sdk)
    components=discovery["selectedComponents"]
    key="output" if a.output_api_only else "platform"
    component="freestanding-"+key
    rec=discovery["components"][component];archive=Path(rec["archive"])
    original=archive.read_bytes();assert archive.is_relative_to(sdk) and rec["archiveMembers"]==(1 if a.output_api_only else 2) and len(original)==rec["archiveBytes"]
    if not a.output_api_only:
        for name,old in LITERALS.items():wrong_literal(original,name,old)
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
            assert not q.stdout.strip()
            return q.stderr.decode(errors="replace")
        result=json.loads(q.stdout);assert result["accepted"] and result["selectedComponents"]==(components if selected else ["core"])
        if not selected:
            assert all(result["work"][key+x]==0 for x in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
        return result
    negatives=[]
    with tempfile.TemporaryDirectory(prefix=".platform-output-controls-",dir=sdk.parent) as tmp:
        root=Path(tmp)/"installed";shutil.copytree(sdk,root,copy_function=os.link)
        target=root/archive.relative_to(sdk);target.unlink();target.write_bytes(original)
        if a.output_api_only:
            changes=[("wrong-output-api-export",wrong_export(original,OUTPUT_API_EXPORT,b"output.obj"),"unexpected or non-callable export")]
        else:
            changes=[("wrong-export",wrong_export(original),"unexpected or non-callable export"),
                     ("wrong-literal-identity",wrong_identity(original),"unexpected platform literal identity")]
            for i,(name,expected) in enumerate(LITERALS.items()):
                changes.append(("wrong-literal-"+str(i+1),wrong_literal(original,name,expected),"unexpected platform literal extent or bytes "+name.decode()))
        if a.stack_only:
            changes=[("wrong-stack-export",wrong_export(original,STACK_EXPORT),"unexpected or non-callable export")]
        if a.clock_only:
            changes=[("wrong-clock-export",wrong_export(original,CLOCK_EXPORT),"unexpected or non-callable export")]
        if a.realtime_only:
            changes=[("wrong-realtime-export",wrong_export(original,REALTIME_EXPORT),"unexpected or non-callable export")]
        if a.rss_only:
            changes=[("wrong-rss-export",wrong_export(original,RSS_EXPORT),"unexpected or non-callable export")]
        for i,(label,damaged,want) in enumerate(changes):
            target.write_bytes(damaged)
            if i==0:probe("unselected-default",root,False,0)
            diagnostic=probe(label,root,True,2)
            assert "native freestanding "+key+" archive:" in diagnostic and want in diagnostic,diagnostic
            negatives.append({"label":label,"diagnostic":diagnostic})
        target.write_bytes(original)
        restored=probe("restored",root,True,0)
        assert restored["components"][component]["archiveBytes"]==len(original)
    assert archive.read_bytes()==original
    result={"scope":"actual-native-opaque-output-archive-control" if a.output_api_only else "actual-native-rss-platform-archive-control" if a.rss_only else "actual-native-realtime-platform-archive-control" if a.realtime_only else "actual-native-clock-platform-archive-control" if a.clock_only else "actual-native-stack-platform-archive-control" if a.stack_only else "actual-native-output-platform-archive-controls","retainedInstallReceipt":str(a.install_receipt),
            "actions":events,"negatives":negatives,"originalArchiveUnchanged":True,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
