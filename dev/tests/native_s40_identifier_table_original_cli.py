#!/usr/bin/env python3
"""One actual causal original identifier_table ordinary Native compile."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","inventory","prior-post-tokenizer","prior-token-kind","prior-arena","directory"):
    p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args()
driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name.startswith("installed-g1-cp54-")
def load(path):return json.loads(path.read_text())
inventory=load(a.inventory.resolve(strict=True))
assert inventory["sourceCount"]==709
rows=[x for x in inventory["sourceInventory"] if x["id"]=="lex/identifier_table"]
assert len(rows)==1;row=rows[0]
src=root/"dev/src/lex/identifier_table.cpp"
assert row["source"]==str(src) and row["relative"]=="dev/src/lex/identifier_table.cpp"
assert row["flags"]==[] and row["sourceBytes"]==src.stat().st_size==3786
post=load(a.prior_post_tokenizer.resolve(strict=True)/"observation.json")
assert post["scope"]=="ordinary-native-original-post-tokenizer" and not post["strictClaim"]
assert post["rc"]==0 and post["objectBytes"]==37536 and post["linkActions"]==post["targetActions"]==0
assert {"_ZN15IdentifierTable6internEPKcj","_Z15FindSimpleTokenPKcjR9TokenKind"}<=set(post["namedPhysicalImports"])
token=a.prior_token_kind.resolve(strict=True);tok=load(token/"observation.json")
assert tok["returnCode"]==0 and tok["inventoryFlags"]==[] and tok["sourceBytes"]==13685
assert Path(tok["source"])==root/"dev/src/lex/token_kind.cpp" and tok["files"]["actual.obj"]==30496
assert (token/"actual.obj").stat().st_size==30496
raw=(token/"physical-symbols.txt").read_text()
for symbol in ("_Z15FindSimpleTokenPKcjR9TokenKind","_Z12FindCKeywordPKcj8CEditionbR9TokenKind"):
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+symbol+r"$",raw,re.M)
arena=a.prior_arena.resolve(strict=True);ar=load(arena/"observation.json")
assert ar["scope"]=="original-native-arena-installed-ownership" and not ar["fullBootstrapClaimed"]
assert ar["actions"]["arena-provider"]["rc"]==0 and ar["actions"]["target"]["rc"]==42
assert ar["linkProof"]["accepted"] and ar["linkProof"]["validatedInputs"] and ar["linkProof"]["validatedImage"]
ad=load(arena/"arena-provider.dependencies.json")
assert ad["accepted"] and ad["complete"] and ad["objectBytes"]==4520
assert Path(ad["source"])==root/"dev/src/support/memory/arena.cpp"
assert (arena/"arena-provider.obj").stat().st_size==4520
# Prerequisite identities recorded and retained; no inference of broad ABI.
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
obs={"scope":"ordinary-native-original-identifier-table","row":row,"inventory":str(a.inventory),
     "priorPostTokenizer":str(a.prior_post_tokenizer),"priorTokenKind":str(token),"priorArena":str(arena),
     "source":str(src),"sourceBytes":3786,"inventoryFlags":[],"argv":argv,"attempted":1,
     "rc":q.returncode,"elapsedNs":elapsed,"linkActions":0,"targetActions":0,"strictClaim":False}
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
assert obj.read_bytes()[:6]==b"\x7fELF\x02\x01" and d["objectBytes"]==obj.stat().st_size
physical=set()
for dep in d["inputs"]:
    path=Path(dep["path"]);st=path.stat()
    assert (st.st_dev,st.st_ino,st.st_size)==(dep["device"],dep["inode"],dep["bytes"])
    physical.add(path.resolve(strict=True))
expected={src,*[root/"dev/src"/h for h in ("lex/identifier_table.h","lex/token_kind.h",
                                           "support/memory/arena.h","support/tool_errors.h")]}
assert expected<=physical and all(x.is_relative_to(root/"dev/src") or x.is_relative_to(sdk/"sysroot") for x in physical)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
header=root/"dev/src/lex/identifier_table.h"
ids={x["entityId"] for x in t["declarations"] if Path(x["file"]).resolve()==header}
assert any(e["name"]=="intern" and e["kind"]=="function" and e["defined"] and e["id"] in ids for e in t["entities"])
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+_ZN15IdentifierTable6internEPKcj$",raw,re.M)
imports=re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M)
obs.update({"objectBytes":obj.stat().st_size,"typedWork":t["work"],"lowering":t["lowering"],
            "dependencyWork":{k:d[k] for k in ("probeAttempts","inputBytes","inputIdentities")},
            "actualExport":"_ZN15IdentifierTable6internEPKcj","namedPhysicalImports":imports})
save();print(json.dumps(obs))
