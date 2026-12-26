#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual counted option prefixes and fixed module type-token serialization."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
p.add_argument("--resume",action="store_true",help="reuse retained accepted object, typed and dependency facts after observation-only failure")
p.add_argument("--replay",action="store_true",help="verify retained complete raw receipts without executing any actions")
a=p.parse_args();assert not (a.resume and a.replay)
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
root=Path(__file__).resolve().parents[2];out=a.directory.resolve();out.mkdir(parents=True,exist_ok=a.resume or a.replay)
fixture=root/"dev/tests/fixtures/native_counted_option_tags"
prefix=root/"dev/cxc_interpret_input_plan.h";bmi=root/"dev/src/driver/native_module_bmi_json.h"
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for key in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(key,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
      "--sdk-component=freestanding-runtime","-ffreestanding","-nostdinc","-nostdinc++","-I",root/"dev","-I",root/"dev/src","-O0"]
actions={};start=time.monotonic_ns()
if a.resume:
    previous=out/"observation.json"
    actions=json.loads(previous.read_text())
    assert set(actions)=={"compile"} and actions["compile"]["rc"]==0
    (out/"initial-observation.json").write_bytes(previous.read_bytes())
elif a.replay:
    previous=out/"observation.json"
    actions=json.loads(previous.read_text())
    assert set(actions)=={"compile","physical-counted-calls","internal-link","target","unknown-extent"}
    assert [actions[x]["rc"] for x in ("compile","physical-counted-calls","internal-link","target","unknown-extent")]==[0,0,0,42,1]
    assert not (out/"completed-actions-before-summary.json").exists()
    (out/"completed-actions-before-summary.json").write_bytes(previous.read_bytes())
def run(name,argv,rc=0,events="execve,execveat,connect"):
    argv=list(map(os.fspath,argv));trace=out/(name+".trace");before=time.monotonic_ns()
    if a.replay:
        actual=actions[name]
        assert actual["argv"]==argv and actual["rc"]==rc
        assert int((out/(name+".exit")).read_text())==rc
        r=subprocess.CompletedProcess(argv,rc,(out/(name+".stdout")).read_bytes(),(out/(name+".stderr")).read_bytes())
        raw=trace.read_text()
    else:
        r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace="+events,"-o",str(trace),*argv],
                         cwd=out,env=env,capture_output=True,timeout=120)
        (out/(name+".stdout")).write_bytes(r.stdout);(out/(name+".stderr")).write_bytes(r.stderr)
        (out/(name+".exit")).write_text(str(r.returncode));raw=trace.read_text()
        actions[name]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-before}
        (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    assert r.returncode==rc,(name,r.stderr)
    return r,raw
src=fixture/"main.cpp";obj=out/"witness.obj";typed=out/"typed.json";deps=out/"deps.json"
compile_argv=[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"-c",src,"-o",obj]
if a.resume or a.replay:
    assert actions["compile"]["argv"]==list(map(os.fspath,compile_argv))
else:run("compile",compile_argv)
t,d=json.loads(typed.read_text()),json.loads(deps.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert d["objectBytes"]==obj.stat().st_size and obj.read_bytes()[:6]==b"\x7fELF\x02\x01"
physical=set()
for row in d["inputs"]:
    path=Path(row["path"]);actual=path.stat()
    assert (actual.st_dev,actual.st_ino,actual.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(path.resolve(strict=True))
assert {src.resolve(),prefix.resolve(),bmi.resolve()}<=physical
assert all(x.is_relative_to(root/"dev") or x.is_relative_to(sdk/"sysroot") for x in physical)
entities={e["id"]:e for e in t["entities"]};types={v["id"]:v for v in t["types"]}
# Typed facts record selected calls and instantiated signatures, not
# instantiated function-body source expression rows. Bind each actual
# selected prefix identity to the one primary, then verify its actual ELF
# call and argument immediates instead of inventing a missing typed row.
def primary(path,name):
    ids={x["entityId"] for x in t["declarations"]
         if Path(x["file"]).name==path.name and Path(x["file"]).resolve(strict=True)==path.resolve(strict=True)
         and entities[x["entityId"]]["name"]==name and not entities[x["entityId"]]["instantiated"]}
    assert len(ids)==1
    return ids.pop()
prefix_primary=primary(prefix,"input_plan_starts")
prefix_ids={e["id"] for e in entities.values() if e["instantiated"] and e["primaryEntityId"]==prefix_primary}
assert len(prefix_ids)==11
prefix_calls=[e for e in t["expressions"] if e["directCall"] and e["entityId"] in prefix_ids]
assert len(prefix_calls)==39 and {e["entityId"] for e in prefix_calls}==prefix_ids
for i in prefix_ids:
    e=entities[i];params=types[e["typeId"]]["parameterTypeIds"]
    assert e["defined"] and len(params)==2
    ref=types[params[1]];array=types[ref["elementTypeId"]];element=types[array["elementTypeId"]]
    assert ref["kind"]=="lvalue-reference" and array["kind"]=="array" and element["fundamental"]=="char" and element["cv"]==1
compare4=[e for e in entities.values() if e["name"]=="compare" and len(types[e["typeId"]]["parameterTypeIds"])==4]
assert len(compare4)==1 and compare4[0]["defined"]
tag_primary=primary(bmi,"quoted_type")
tag_ids={e["id"] for e in entities.values() if e["instantiated"] and e["primaryEntityId"]==tag_primary}
typed_tags=[e for e in t["expressions"] if e["directCall"] and e["entityId"] in tag_ids]
assert len(tag_ids)==1 and len(typed_tags)==5
machine,_=run("physical-counted-calls",["/usr/bin/objdump","-drC",obj])
blocks=re.split(r"(?m)(?=^[0-9a-f]+ <.*>:$)",machine.stdout.decode())
prefix_extents=[];tag_lengths={}
for block in blocks:
    head=block.splitlines()[0] if block else ""
    if "cxc::interpretation::input_plan_starts<" in head:
        n=int(re.search(r"input_plan_starts<(\d+)ul>",head)[1])
        plt=[line for line in block.splitlines() if "R_X86_64_PLT32" in line]
        assert len(plt)==1 and "std::string::compare(unsigned long, unsigned long, char const*, unsigned long) const" in plt[0],(n,plt)
        before=block[:block.index(plt[0])]
        for reg in ("edx","r8d"):
            if n==1:assert re.search(r"\bxor\s+%"+reg+",%"+reg,before),(n,reg)
            else:assert re.search(r"\bmov\s+\$0x"+format(n-1,"x")+r",%"+reg,before),(n,reg)
        assert re.search(r"\bxor\s+%esi,%esi",before)
        prefix_extents.append(n)
    elif "driver::native_module_json_detail::quoted_type<" in head:
        sink=re.search(r"quoted_type<(.*?)>",head)[1]
        plt=[line for line in block.splitlines() if "R_X86_64_PLT32" in line]
        assert len(plt)==5 and all("quoted_bytes<"+sink+">" in line and "char const*, unsigned long" in line for line in plt),(sink,plt)
        lengths=[int(x,16) for x in re.findall(r"\bmov\s+\$0x([0-9a-f]+),%edx",block)]
        assert lengths==[4,3,3,4,7],(sink,lengths)
        assert sink not in tag_lengths
        tag_lengths[sink]=lengths
assert len(prefix_extents)==len(prefix_ids) and sorted(prefix_extents)==[1,2,3,4,5,8,10,12,14,16,21]
assert set(tag_lengths)=={"std::string","cx::native::OutputStream"}
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,"-o",app])
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
r,raw=run("target",[app],42,"execve,execveat,connect,mmap,munmap")
expected=(b'[{"name":"n","symbol":"s","returnType":"bool",'
          b'"parameterTypes":["void","i32","u32","bool","invalid"],'
          b'"file":"f","line":1,"column":2,"linkage":"C",'
          b'"attachment":"global-module","noexcept":true}]')
assert r.stdout==expected and r.stderr==b"",r.stdout
maps={};allocations=releases=0
for line in raw.splitlines():
    m=re.search(r'\bmmap\(NULL, (\d+), .*MAP_ANONYMOUS.*\)\s+= (0x[0-9a-f]+)',line)
    if m:
        assert m[2] not in maps;maps[m[2]]=int(m[1]);allocations+=1
    m=re.search(r'\bmunmap\((0x[0-9a-f]+), (\d+)\)\s+= 0',line)
    if m:
        assert maps.pop(m[1])==int(m[2]);releases+=1
assert not maps and allocations==releases and allocations>0
bad=fixture/"pointer_prefix.cpp";badobj=out/"unknown-extent.obj";diag=out/"unknown-extent.diagnostics.json"
run("unknown-extent",[*base,"--diagnostic-facts="+str(diag),"-c",bad,"-o",badobj],1)
negative=json.loads(diag.read_text())
assert not negative["accepted"] and negative["complete"] and not badobj.exists()
badline=next(i for i,line in enumerate(bad.read_text().splitlines(),1) if "input_plan_starts(" in line)
assert any(x["stage"]=="semantic" and Path(x["location"]["file"]).resolve(strict=True)==bad.resolve() and x["location"]["line"]==badline
           for x in negative["diagnostics"]),negative
callsites=re.findall(r'input_plan_starts\([^,]+,\s*"([^"]*)"\)',prefix.read_text())
assert len(callsites)==15 and len(set(callsites))==14
summary={"scope":"native-counted-option-prefix-bmi-type-tags","fullNativeStrictSelfBootstrapAccepted":False,
         "actualLiteralCallsites":callsites,"typedPrefixCalls":len(prefix_calls),"typedPrefixInstances":len(prefix_ids),
         "physicalPrefixExtents":sorted(prefix_extents),"physicalCountedCompareCalls":len(prefix_extents),"physicalCompareParameterCount":4,
         "typedStringTagCalls":len(typed_tags),"physicalTagLengths":tag_lengths,
         "targetGroups":8,"ownerMaps":allocations,"ownerReleases":releases,"objectBytes":obj.stat().st_size,
         "physicalInputCount":len(physical),"typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"actualNegative":negative,"actions":actions,"elapsedNs":time.monotonic_ns()-start,"observationReplayOnly":a.replay}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n");print(json.dumps(summary))
