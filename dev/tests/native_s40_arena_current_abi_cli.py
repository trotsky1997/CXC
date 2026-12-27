#!/usr/bin/env python3
"""One necessary original Arena recompile after actual historical EH TLS ABI refusal."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inventory","prior-api","prior-arena","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name.startswith("installed-g1-cp55-")
def load(path):return json.loads(path.read_text())
inv=load(a.inventory.resolve(strict=True))
rows=[x for x in inv["sourceInventory"] if x["id"]=="support/memory/arena"]
assert inv["sourceCount"]==709 and len(rows)==1;row=rows[0]
src=root/"dev/src/support/memory/arena.cpp"
assert row["flags"]==[] and row["sourceBytes"]==src.stat().st_size==1590
assert row["source"]==str(src) and row["relative"]=="dev/src/support/memory/arena.cpp"
old=a.prior_arena.resolve(strict=True);prior=a.prior_api.resolve(strict=True)
ar=load(old/"observation.json");ob=load(prior/"observation.json")
assert ar["scope"]=="original-native-arena-installed-ownership" and not ar["fullBootstrapClaimed"]
assert ar["actions"]["arena-provider"]["rc"]==0 and ar["actions"]["target"]["rc"]==42
assert ar["linkProof"]["accepted"] and ar["linkProof"]["validatedInputs"] and ar["linkProof"]["validatedImage"]
assert (old/"arena-provider.obj").stat().st_size==4520
assert ob["scope"]=="ordinary-native-retained-original-identifier-table-api" and not ob["strictClaim"]
assert not ob["providerCompileReplayed"] and ob["actions"]["consumer"]["rc"]==0
assert ob["actions"]["internal-link"]["rc"]==1 and "target" not in ob["actions"]
assert (prior/"consumer.obj").stat().st_size==49488 and not (prior/"witness.app").exists()
assert not (prior/"link.json").exists()
assert (prior/"internal-link.stderr").read_text().strip()=="ERROR: ordinary relocation cannot address thread-local storage"
assert ob["providers"]["arena"]["object"]==str(old/"arena-provider.obj")
for role,n in (("arena",6),("identifier",138),("token",8),("consumer",332)):
    raw=(prior/(role+"-symbols.txt")).read_text()
    rel=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
    assert rel==(["R_X86_64_PC32"]*n if role=="arena" else ["R_X86_64_TPOFF32"]*n)
    assert re.search(r"\b"+("NOTYPE" if role=="arena" else "TLS")+r"\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
olddep=load(old/"arena-provider.dependencies.json")
assert olddep["accepted"] and olddep["complete"] and olddep["objectBytes"]==4520 and Path(olddep["source"])==src
for x in olddep["inputs"]:
    path=Path(x["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(x["device"],x["inode"],x["bytes"])
oldargv=ar["actions"]["arena-provider"]["argv"]
assert all(x in oldargv for x in ("--backend=native","--target=linux","--compile-device=cpu",
                "-std=c++23","--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"))
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH",
          "CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
# Actual prior accepted same original producer flags, changed driver/sysroot only.
# Original inventory source flags are empty; no extra host or source include path.
argv=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-nostdinc","-nostdinc++","-I",str(root/"dev/src"),*row["flags"],"--diagnostic-facts="+str(diag),
      "--dependency-facts="+str(deps),"--typed-facts="+str(typed),"-c",str(src),"-o",str(obj)]
trace=out/"compile.trace";start=time.monotonic_ns()
q=subprocess.run(["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect",
                  "-o",str(trace),*argv],cwd=out,env=env,capture_output=True,timeout=120)
elapsed=time.monotonic_ns()-start
(out/"stdout").write_bytes(q.stdout);(out/"stderr").write_bytes(q.stderr)
obs={"scope":"ordinary-native-original-arena-current-eh-abi","row":row,"inventory":str(a.inventory),
     "priorArena":str(old),"priorRefusedApi":str(prior),"source":str(src),"sourceBytes":1590,"inventoryFlags":[],
     "argv":argv,"attempted":1,"rc":q.returncode,"elapsedNs":elapsed,"linkActions":0,"targetActions":0,
     "strictClaim":False,"previousArenaPc32":6,"previousArenaTpoff32":0}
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
assert {src,root/"dev/src/support/memory/arena.h"}<=physical
assert all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
rel=re.findall(r"\b(R_X86_64_\w+)\s+\S+\s+__cppgm_eh_top\b",raw)
assert rel and set(rel)=={"R_X86_64_TPOFF32"} and re.search(r"\bTLS\s+GLOBAL\s+DEFAULT\s+UND\s+__cppgm_eh_top$",raw,re.M)
exports={"allocate_slow":"_ZN5Arena13allocate_slowEmm","rewind":"_ZN5Arena6rewindERKNS_4MarkE",
         "destructor":"_ZN5ArenaD1Ev","destructorAlternate":"_ZN5ArenaD2Ev"}
for symbol in exports.values():assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M)
for name in ("allocate_slow","rewind"):
    assert any(e["name"]==name and e["kind"]=="function" and e["defined"] for e in t["entities"])
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualExports":exports,"namedPhysicalImports":re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M),
            "actualArenaPc32":0,"actualArenaTpoff32":len(rel),"ehTopSymbolType":"TLS UND"})
save();print(json.dumps(obs))
