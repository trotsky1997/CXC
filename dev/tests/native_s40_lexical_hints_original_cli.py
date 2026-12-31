#!/usr/bin/env python3
"""One actual original native lexical hints provider ordinary CPU compile."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inventory","prior-lexer","prior-classify","prior-cpu","directory"):
    p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--prior-refusal",type=Path)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
retry=a.prior_refusal is not None
assert sdk.name.startswith("installed-g1-cp63-") if retry else sdk.name=="installed-g1-cp61-unexpected-strict-source-range-runtime"
def load(path):return json.loads(path.read_text())
inv=load(a.inventory.resolve(strict=True))
rows=[x for x in inv["sourceInventory"] if x["id"]=="gpu_compile/native_lexical_hints"]
assert inv["sourceCount"]==709 and len(rows)==1;row=rows[0]
src=root/"dev/src/gpu_compile/native_lexical_hints.cpp"
actual_bytes=4832 if retry else 4793
assert row["flags"]==[] and row["sourceBytes"]==4793 and src.stat().st_size==actual_bytes
assert row["source"]==str(src) and row["relative"]=="dev/src/gpu_compile/native_lexical_hints.cpp"
lex=a.prior_lexer.resolve(strict=True);classification=a.prior_classify.resolve(strict=True)
l=load(lex/"observation.json");c=load(classification/"observation.json")
for prev,path,scope,source_bytes,obj_bytes in (
    (l,lex,"ordinary-native-original-pp-lexer",28642,120952),
    (c,classification,"ordinary-native-original-classification-route",3143,46848)):
    assert prev["scope"]==scope and prev["rc"]==0 and not prev["strictClaim"]
    assert prev["sourceBytes"]==source_bytes and prev["objectBytes"]==obj_bytes
    assert prev["linkActions"]==prev["targetActions"]==0 and (path/"actual.obj").stat().st_size==obj_bytes
if retry:
    prior=a.prior_refusal.resolve(strict=True)
    prev=load(prior/"observation.json")
    assert prev["scope"]=="ordinary-native-original-native-lexical-hints" and prev["rc"]==1
    assert prev["row"]==row and prev["sourceBytes"]==4793 and not prev["strictClaim"]
    assert prev["linkActions"]==prev["targetActions"]==0 and not (prior/"actual.obj").exists()
    assert prev["argv"][0]==c["argv"][0]
    q=prev["actualDiagnostics"];assert q["complete"] and not q["accepted"] and q["diagnosticCount"]==1
    first=q["diagnostics"][0]
    assert first["stage"]=="semantic" and first["message"]=="no member of that name"
    assert first["location"]["file"]==str(src) and first["location"]["line"]==33 and first["location"]["column"]==35
    text=src.read_text()
    assert text.count("push_back(PhysicalLexRun{")==3 and ".emplace_back(" not in text
else:assert c["argv"][0]==str(driver)
symbol="_ZN3cxc11gpu_compile20native_lexical_hintsERKSsRKSt6vectorINS0_9ByteClassESaIS4_EENS0_6DeviceEb"
assert symbol in l["namedPhysicalImports"]
assert {"_ZN3cxc11gpu_compile12classify_cpuERKSs","_ZN3cxc11gpu_compile8flow_cpuERKNS0_9FlowGraphEj"}<=set(c["namedPhysicalImports"])
# Already accepted actual corrected CPU provider in previous liveness work:
# no fresh recompile or claim of a matching general ABI.
cpu=a.prior_cpu.resolve(strict=True);cd=load(cpu/"stages_cpu.dependencies.json")
assert cd["accepted"] and cd["complete"] and cd["objectBytes"]==114776
assert Path(cd["source"])==root/"dev/src/gpu_compile/stages_cpu.cpp"
assert (cpu/"stages_cpu.obj").stat().st_size==114776
assert any(Path(x["path"])==Path(cd["source"]) and x["bytes"]==5294 for x in cd["inputs"])
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src"),*row["flags"],"--typed-facts="+str(typed),
      "--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)]
trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                  "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
elapsed=time.monotonic_ns()-start
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr)
obs={"scope":"ordinary-native-original-native-lexical-hints","row":row,"inventory":str(a.inventory),
     "priorLexer":str(lex),"priorClassify":str(classification),"priorCpu":str(cpu),"source":str(src),"sourceBytes":actual_bytes,
     "inventoryFlags":[],"argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,"linkActions":0,
     "targetActions":0,"strictClaim":False}
if retry:obs.update({"priorOriginalRefusal":str(a.prior_refusal),"recordedInventorySourceBytes":4793})
def save():(out/"observation.json").write_text(json.dumps(obs,indent=2)+"\n")
save()
assert re.findall(r'execve\("([^"]+)"',trace.read_text())==[argv[0]]
assert "execveat(" not in trace.read_text() and "connect(" not in trace.read_text()
if q.returncode:
    assert not obj.exists()
    if diag.exists():obs["actualDiagnostics"]=load(diag)
    save();print(json.dumps(obs));print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t=load(typed);d=load(deps);g=load(diag)
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"]
assert g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
physical=set()
for x in d["inputs"]:
    path=Path(x["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
    physical.add(path.resolve(strict=True))
header=root/"dev/src/gpu_compile/native_lexical_hints.hpp"
assert {src,header,root/"dev/src/gpu_compile/stages.hpp"}<=physical
assert all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
ids={x["entityId"] for x in t["declarations"] if Path(x["file"]).resolve()==header}
assert any(e["name"]=="native_lexical_hints" and e["kind"]=="function" and e["defined"] and e["id"] in ids for e in t["entities"])
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M)
imports=re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)
rel=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
assert not rel or (set(rel)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M))
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualExport":symbol,"namedPhysicalImports":imports,"actualEhTpoff32":len(rel)})
save();print(json.dumps(obs))
