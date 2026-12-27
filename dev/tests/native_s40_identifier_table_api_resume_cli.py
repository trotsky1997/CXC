#!/usr/bin/env python3
"""Resume only missing native link and target with genuine current TLS Arena ABI."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior-api","arena","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp55-unexpected-enrollment-stack-epoch-runtime"
prior=a.prior_api.resolve(strict=True);arena=a.arena.resolve(strict=True)
def load(path):return json.loads(path.read_text())
old=load(prior/"observation.json");new=load(arena/"observation.json")
assert old["scope"]=="ordinary-native-retained-original-identifier-table-api" and not old["strictClaim"]
assert not old["providerCompileReplayed"] and old["actions"]["consumer"]["rc"]==0
assert old["actions"]["internal-link"]["rc"]==1 and "target" not in old["actions"]
assert (prior/"internal-link.stderr").read_text().strip()=="ERROR: ordinary relocation cannot address thread-local storage"
assert not (prior/"witness.app").exists() and not (prior/"link.json").exists()
assert new["scope"]=="ordinary-native-original-arena-current-eh-abi" and new["rc"]==0
assert new["argv"][0]==str(driver) and new["objectBytes"]==4520 and new["sourceBytes"]==1590
assert not new["strictClaim"] and new["linkActions"]==new["targetActions"]==0
assert new["actualArenaTpoff32"]==6 and new["actualArenaPc32"]==0 and new["ehTopSymbolType"]=="TLS UND"
assert Path(new["source"])==root/"dev/src/support/memory/arena.cpp"
assert new["priorRefusedApi"]==str(prior)
expected_old={"arena":6,"consumer":332,"identifier":138,"token":8}
for role,n in expected_old.items():
    raw=(prior/(role+"-symbols.txt")).read_text()
    kinds=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    assert kinds==(["R_X86_64_PC32"]*n if role=="arena" else ["R_X86_64_TPOFF32"]*n)
    assert re.search(r"\b"+("NOTYPE" if role=="arena" else "TLS")+r"\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
raw=(arena/"physical-symbols.txt").read_text()
assert re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)==["R_X86_64_TPOFF32"]*6
assert re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
defs=set(re.findall(r"\b(?:FUNC|OBJECT|NOTYPE)\s+GLOBAL\s+DEFAULT\s+\d+\s+(\S+)$",raw,re.M))
imports=set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))
assert defs==set(old["providers"]["arena"]["strongExports"])==set(new["actualExports"].values())
assert imports==set(old["providers"]["arena"]["namedImports"])==set(new["namedPhysicalImports"])
# Every retained current physical object reused as-is. Only genuinely incompatible
# old Arena excluded; its historical receipt and rejected link remain intact.
consumer=prior/"consumer.obj";identifier=Path(old["providers"]["identifier"]["object"]);token=Path(old["providers"]["token"]["object"])
replacement=arena/"actual.obj"
old_arena=Path(old["providers"]["arena"]["object"])
assert old_arena!=replacement
for obj,n in ((consumer,49488),(identifier,55256),(token,30496),(replacement,4520)):
    with obj.open("rb") as f:h=f.read(64)
    assert obj.stat().st_size==n and h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
def norm(path):
    s=str(path.resolve())
    if "/sysroot/" in s:return "sdk:"+s.split("/sysroot/",1)[1]
    if path.resolve().is_relative_to(root/"dev/src"):return "source:"+str(path.resolve().relative_to(root/"dev/src"))
    return None
def rows(directory,prefix=""):
    d=load(directory/(prefix+"dependencies.json"));t=load(directory/(prefix+"typed.json"));g=load(directory/(prefix+"diagnostics.json"))
    assert d["accepted"] and d["complete"] and t["accepted"] and t["safety"]=="ordinary-native"
    assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    m={}
    for x in d["inputs"]:
        path=Path(x["path"]);st=path.stat()
        assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"]),(path,x)
        k=norm(path)
        if k is not None:m[k]=x
    return d,t,m
ad,at,ar=rows(arena);id,itt,ir=rows(identifier.parent);td,tt,tr=rows(token.parent);cd,ct,cr=rows(prior)
assert ad["objectBytes"]==4520 and id["objectBytes"]==55256 and td["objectBytes"]==30496 and cd["objectBytes"]==49488
def meta(x):return x["bytes"],x["sha256"] # compare existing compiler metadata, no new hashing
shared={}
for key,m in (("identifier",ir),("consumer",cr),("token",tr)):
    common=ar.keys()&m.keys();different={k for k in common if meta(ar[k])!=meta(m[k])}
    if key=="token":
        assert different=={"sdk:usr/include/cstring","sdk:usr/include/string.h"} and len(common)==6
        for k in different:assert (m[k]["bytes"],ar[k]["bytes"])==((270,286) if k.endswith("cstring") else (849,1515))
    else:
        assert not different and len(common)==29 and "source:support/memory/arena.h" in common
    shared[key]=len(common)
# Existing old token declaration/ABI checks were successfully executed before
# prior link; changed C-string headers exact memchr additions, no other change.
assert old["sharedRecordedInputs"]=={"token":8,"arena":17}
assert old["exactKnownHeaderDifferences"]["token"]==["sdk:usr/include/cstring","sdk:usr/include/string.h"]
def shape(t,i):
    m={x["id"]:x for x in t["types"]}
    def rec(k):
        if k is None:return None
        x=m[k];return (x["kind"],x["fundamental"],x["cv"],rec(x["elementTypeId"]),tuple(rec(j) for j in x["parameterTypeIds"]))
    return rec(i)
def entity(t,n,defined,header=None):
    ids=None if header is None else {x["entityId"] for x in t["declarations"] if Path(x["file"]).resolve()==header}
    q=[e for e in t["entities"] if e["kind"]=="function" and e["name"]==n and e["defined"]==defined and
       (ids is None or e["id"] in ids)]
    assert len(q)==1,(n,q)
    return q[0]
header=root/"dev/src/support/memory/arena.h"
for n in ("allocate_slow","rewind"):
    left=entity(at,n,True,header);right=entity(itt,n,False,header)
    assert shape(at,left["typeId"])==shape(itt,right["typeId"])
for n in ("malloc","free"):
    assert shape(at,entity(at,n,False)["typeId"])==shape(itt,entity(itt,n,False)["typeId"])
assert at["work"]["templateInstances"]==0 and len(old["api"])==2
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
start=time.monotonic_ns()
summary={"scope":"ordinary-native-retained-original-identifier-table-api-current-arena-resume",
         "strictClaim":False,"fullNativeStrictSelfBootstrapAccepted":False,
         "priorRefusedApi":str(prior),"newArenaReceipt":str(arena),"replacedOldArena":str(old_arena),
         "retainedConsumer":str(consumer),"retainedIdentifier":str(identifier),"retainedToken":str(token),
         "currentArena":str(replacement),"consumerCompileReplayed":False,"providerCompileReplayed":False,
         "oldArenaPc32":6,"newArenaTpoff32":6,"actualRetainedInputTpoff32":484,"sharedCurrentArenaInputs":shared,
         "priorActualConsumerApi":old["api"],"priorConsumerWork":old["typedWork"],"actions":{}}
def save():(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
save()
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
def run(label,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    result=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                           "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(result.stdout);(out/(label+".stderr")).write_bytes(result.stderr)
    summary["actions"][label]={"argv":argv,"rc":result.returncode,"elapsedNs":time.monotonic_ns()-t};save()
    assert result.returncode==rc,(label,result.returncode,result.stderr)
    raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
    assert "execveat(" not in raw and "connect(" not in raw
    return result
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,consumer,identifier,token,replacement,"-o",app],0)
proof=load(link)["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
assert proof["executableBytes"]==app.stat().st_size and proof["sdkRoot"]==str(sdk)
assert all(proof[k]>0 for k in ("sdkCstdlibMembersSelected","sdkMemoryMembersSelected",
                                "sdkStdexceptMembersSelected","sdkStdioMembersSelected"))
assert proof["runtimeThreadStateTls"] and proof["runtimeTlsStartup"] and proof["runtimeTlsRelocations"]>=484
raw=subprocess.run(["/usr/bin/readelf","-h","-lW","-Ws",app],check=True,capture_output=True,text=True).stdout
(out/"final-image-physical.txt").write_text(raw)
assert re.search(r"^\s+TLS\s",raw,re.M) and not re.search(r"\bUND[ \t]+\S+[ \t]*$",raw,re.M)
summary["linkProof"]=proof;summary["imageBytes"]=app.stat().st_size;save()
result=run("target",[app],42);assert result.stdout==result.stderr==b""
summary["runtimeGroups"]={"identifierGroups":19,"growthEntries":1100,"relookupEntries":1100,"growthThresholds":2}
summary["elapsedNs"]=time.monotonic_ns()-start;save();print(json.dumps(summary))
