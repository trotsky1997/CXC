#!/usr/bin/env python3
"""Execute one genuine direct API consumer, reusing the retained original producer."""
import argparse,json,os,re,subprocess,time
from pathlib import Path

p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","prior","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
source_root=a.source_root.resolve(strict=True);prior=a.prior.resolve(strict=True)
src=(Path(__file__).resolve().parent/"fixtures/native_pp_arithmetic_api/main.cpp").resolve(strict=True)
producer=prior/"actual.obj";ob=json.loads((prior/"observation.json").read_text())
pt=json.loads((prior/"typed.json").read_text())
pd=json.loads((prior/"dependencies.json").read_text())
assert ob["returnCode"]==0 and ob["attempted"]==1 and ob["argv"][0]==str(driver)
assert ob["inventoryFlags"]==[] and ob["sourceBytes"]==5864
assert pt["accepted"] and pt["safety"]=="ordinary-native" and pd["accepted"] and pd["complete"]
assert producer.stat().st_size==pd["objectBytes"]==4632
assert Path(ob["source"])==source_root/"dev/src/preprocess/expr/pp_arithmetic.cpp"
header=source_root/"dev/src/preprocess/expr/pp_arithmetic.h"
assert any(Path(x["path"])==header for x in pd["inputs"])
for row in pd["inputs"]:
    q=Path(row["path"]);st=q.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
start=time.monotonic_ns()
base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding",
      "-O0","-fno-strict-aliasing","-I"+str(source_root/"dev/src")]
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):
    env.pop(k,None)
actions={}
def run(label,argv,rc):
    argv=list(map(os.fspath,argv));trace=out/(label+".trace");t=time.monotonic_ns()
    r=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                      "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
    (out/(label+".stdout")).write_bytes(r.stdout);(out/(label+".stderr")).write_bytes(r.stderr)
    actions[label]={"argv":argv,"rc":r.returncode,"elapsedNs":time.monotonic_ns()-t}
    (out/"observation.json").write_text(json.dumps(actions,indent=2)+"\n")
    assert r.returncode==rc,(label,r.stderr)
    raw=trace.read_text()
    assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]] and "execveat(" not in raw and "connect(" not in raw
    return r
def symbols(label,obj):
    raw=subprocess.run(["/usr/bin/readelf","-Ws",obj],check=True,capture_output=True,text=True).stdout
    (out/(label+"-symbols.txt")).write_text(raw)
    return raw
names={"PPOperatorPrecedence":"_Z20PPOperatorPrecedence10PPOperator",
       "ApplyPPUnary":"_Z12ApplyPPUnary10PPOperator7PPValueRS0_",
       "ApplyPPBinary":"_Z13ApplyPPBinary10PPOperator7PPValueS0_RS0_"}
raw=symbols("retained-producer",producer)
for name in names.values():
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(name)+r"$",raw,re.M)
assert not re.search(r"\bUND[ \t]+\S+",raw)
obj=out/"consumer.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
run("consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),
                "--diagnostic-facts="+str(diag),"-c",src,"-o",obj],0)
t=json.loads(typed.read_text());d=json.loads(deps.read_text());g=json.loads(diag.read_text())
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for row in d["inputs"]:
    q=Path(row["path"]);st=q.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    physical.add(q.resolve(strict=True))
assert {header,src}<=physical and all(q in (header,src) or q.is_relative_to(sdk/"sysroot") for q in physical)
actual={}
for name in names:
    entries=[e for e in t["entities"] if e["kind"]=="function" and e["name"]==name]
    assert len(entries)==1 and not entries[0]["defined"],entries
    eid=entries[0]["id"]
    calls=[x for x in t["expressions"] if x["directCall"] and x["entityId"]==eid]
    assert calls and all(Path(x["file"]).resolve(strict=True)==src for x in calls)
    assert any(x["entityId"]==eid and Path(x["file"]).resolve(strict=True)==header for x in t["declarations"])
    actual[name]={"entityId":eid,"directCallSites":len(calls)}
raw=symbols("consumer",obj)
for name in names.values():
    assert re.search(r"\bUND\s+"+re.escape(name)+r"$",raw,re.M)
app=out/"witness.app";link=out/"link.json"
run("internal-link",[*base,"--linker=cxclinker","--link-facts",link,obj,producer,"-o",app],0)
proof=json.loads(link.read_text())["proof"]
assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
r=run("target",[app],42)
assert r.stdout==r.stderr==b""
summary={"scope":"ordinary-native-original-pp-arithmetic-api","fullNativeStrictSelfBootstrapAccepted":False,
         "retainedProducer":str(producer),"producerCompileReplayed":False,"producerBytes":producer.stat().st_size,
         "consumerBytes":obj.stat().st_size,"imageBytes":app.stat().st_size,"api":actual,
         "runtimeChecks":{"precedence":22,"unary":7,"binary":35},
         "typedWork":t["work"],"dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
         "link":proof,"actions":actions,"elapsedNs":time.monotonic_ns()-start}
(out/"observation.json").write_text(json.dumps(summary,indent=2)+"\n")
print(json.dumps(summary))
