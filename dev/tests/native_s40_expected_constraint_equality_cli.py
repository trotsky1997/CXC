#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual two production constraint-observation identity/equality scopes."""
import argparse,json,os,re,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):p.add_argument("--"+k,type=Path,required=True)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
src=root/"dev/tests/fixtures/native_expected_constraint_equality/main.cpp";header=root/"dev/src/sema/native_expected_constraint_observations.h"
assert src.stat().st_size==3930 and header.stat().st_size==7464
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
report={"scope":"ordinary-native-expected-constraint-record-equality","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
    "actions":{},"strictClaim":False,"wholeSemaVerified":False}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
def action(name,argv,trace=False,env=None):
    command=["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(out/(name+".trace")),*argv] if trace else argv
    start=time.monotonic_ns();q=subprocess.run(command,cwd=out,env=env,capture_output=True,timeout=120)
    report["actions"][name]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,"stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr)}
    (out/(name+".stdout")).write_bytes(q.stdout);(out/(name+".stderr")).write_bytes(q.stderr);save()
    return q
host=out/"host-unit"
q=action("host-compile",["/usr/bin/g++","-std=c++23","-O0","-I"+str(root/"dev/src"),str(src),"-o",str(host)])
if q.returncode:print(q.stderr.decode(errors="replace"));raise SystemExit(1)
report["actions"]["host-compile"]["imageBytes"]=host.stat().st_size;save()
q=action("host-target",[str(host)]);assert q.returncode==42 and not q.stdout and not q.stderr
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
    "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
q=action("compile",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),"-c",str(src),"-o",str(obj)],True,env)
def only_native(name):
    tr=(out/(name+".trace")).read_text()
    assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
only_native("compile")
if q.returncode:assert not obj.exists();print(q.stderr.decode(errors="replace"));raise SystemExit(1)
t,d,g=(json.loads(x.read_text()) for x in (typed,deps,diag))
assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
with obj.open("rb") as f:h=f.read(64)
assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
assert d["objectBytes"]==obj.stat().st_size
inputs=set()
for row in d["inputs"]:
    p=Path(row["path"]);s=p.stat();assert (s.st_dev,s.st_ino,s.st_size)==(row["device"],row["inode"],row["bytes"]);inputs.add(p.resolve(strict=True))
assert {src,header,root/"dev/src/sema/entity_records.h",root/"dev/src/syntax/ast_declarations.h"}<=inputs
assert root/"dev/src/sema/semantic_unit.h" not in inputs and all(x.is_relative_to(root) or x.is_relative_to(sdk/"sysroot") for x in inputs)
raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
(out/"physical-symbols.txt").write_text(raw)
assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+main$",raw,re.M)
report["actions"]["compile"].update(objectBytes=obj.stat().st_size,namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
    inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"]);save()
image=out/"fixture";proof_path=out/"link.json"
q=action("link",[*base,"--linker=cxclinker","--link-facts",str(proof_path),str(obj),"-o",str(image)],True,env);only_native("link")
assert q.returncode==0
proof=json.loads(proof_path.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
report["imageBytes"]=image.stat().st_size;save()
q=action("target",[str(image)],False,env);assert q.returncode==42 and not q.stdout and not q.stderr
report["fixtureObserved"]=True;save();print(json.dumps(report))
