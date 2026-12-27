#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Real production BMI reader path behavior; targeted maintenance or retained selected Native owner."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("source-root","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--compiler",type=Path);p.add_argument("--native-bmi-owner",type=Path)
a=p.parse_args();root=a.source_root.resolve(strict=True);out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
src=root/"dev/tests/fixtures/native_pinned_module_bmi/main.cpp";owner=root/"dev/src/driver/native_module_bmi.cpp"
assert src.stat().st_size==2466 and owner.stat().st_size==8530 and bool(a.compiler)==bool(a.native_bmi_owner)
report={"scope":"production-pinned-module-bmi-path-controls","native":bool(a.compiler),"actions":{}}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
def action(name,argv,cwd=out,trace=False,env=None):
    command=["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(out/(name+".trace")),*argv] if trace else argv
    start=time.monotonic_ns();q=subprocess.run(command,cwd=cwd,env=env,capture_output=True,timeout=120 if trace else 30)
    report["actions"][name]={"argv":argv,"cwd":str(cwd),"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,
        "stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr)}
    (out/(name+".stdout")).write_bytes(q.stdout);(out/(name+".stderr")).write_bytes(q.stderr);save()
    return q
image=out/"fixture";env=None
if a.compiler:
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert sdk.name=="installed-g1-cp163-selected-pinned-regular-read-runtime" and driver.stat().st_size==37776984
    prior=a.native_bmi_owner.resolve(strict=True);ob=json.loads((prior/"observation.json").read_text())
    provider=prior/"actual.obj"
    assert ob["rc"]==0 and ob["argv"][0]==str(driver) and ob["source"]==str(owner) and ob["objectBytes"]==provider.stat().st_size
    assert ob["actualStrongRole"]=="_ZN6driver22read_native_module_bmiERKSsRNS_15NativeModuleBmiERNS_19NativeModuleBmiWorkERSsm"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
    for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
    base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
        "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-fno-strict-aliasing","-I"+str(root/"dev/src")]
    consumer=out/"consumer.obj";dep=out/"consumer.dependencies.json";dg=out/"consumer.diagnostics.json";typed=out/"consumer.typed.json"
    q=action("native-consumer",[*base,"--typed-facts="+str(typed),"--dependency-facts="+str(dep),"--diagnostic-facts="+str(dg),"-c",str(src),"-o",str(consumer)],trace=True,env=env)
    assert q.returncode==0
    dt=json.loads(dep.read_text());gt=json.loads(dg.read_text());tt=json.loads(typed.read_text())
    assert dt["accepted"] and dt["complete"] and dt["objectBytes"]==consumer.stat().st_size and gt["accepted"] and gt["complete"] and tt["accepted"]
    for row in dt["inputs"]:
        st=Path(row["path"]).stat();assert (st.st_dev,st.st_ino,st.st_size)==(row["device"],row["inode"],row["bytes"])
    q=action("native-link",[*base,"--linker=cxclinker","--link-facts",str(out/"link.json"),str(provider),str(consumer),"-o",str(image)],trace=True,env=env)
    assert q.returncode==0
    proof=json.loads((out/"link.json").read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
    for role in ("native-consumer","native-link"):
        tr=(out/(role+".trace")).read_text();assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
else:
    # Focused maintenance verification links the actual producer source
    # and the same source-owned Linux provider. No product fallback.
    q=action("host-compile",["/usr/bin/g++","-std=c++23","-O0","-I"+str(root/"dev/src"),"-I"+str(root/"sdk/runtime/include"),
        str(src),str(owner),str(root/"sdk/runtime/native_pinned_regular_read_linux.cpp"),"-o",str(image)])
    if q.returncode:print(q.stderr.decode(errors="replace"));raise SystemExit(1)
report["imageBytes"]=image.stat().st_size;save()
arena=out/"arena";arena.mkdir();real=arena/"real";real.mkdir();valid=real/"valid.bmi"
q=action("write",[str(image),"write",str(valid)],arena,env=env);assert q.returncode==42 and not q.stdout and not q.stderr
extent=valid.stat().st_size;expected=f"bmi {extent} 1\n".encode();report["bmiBytes"]=extent;save()
(real/"leaf-link").symlink_to(valid)
(arena/"dir-link").symlink_to(real,target_is_directory=True)
(real/"empty.bmi").write_bytes(b"")
(real/"corrupt.bmi").write_bytes(b"not-BMI"+bytes(45))
os.mkfifo(real/"fifo")
cases=[
 ("absolute","read",str(valid),expected),
 ("relative","read","real/valid.bmi",expected),
 ("dots-and-separators","read","./real//./valid.bmi",expected),
 ("parent-traversal","path","real/../real/valid.bmi",b""),
 ("intermediate-link","path","dir-link/valid.bmi",b""),
 ("leaf-link","path","real/leaf-link",b""),
 ("trailing-separator","path","real/valid.bmi/",b""),
 ("directory","path","real/.",b""),
 ("missing","path","real/missing.bmi",b""),
 ("fifo","path","real/fifo",b""),
 ("extent","extent","real/valid.bmi",b""),
 ("empty","corrupt","real/empty.bmi",b""),
 ("corrupt","corrupt","real/corrupt.bmi",b""),
]
for name,mode,path,stdout in cases:
    q=action(name,[str(image),mode,path],arena,env=env)
    assert q.returncode==42 and q.stdout==stdout and not q.stderr,(name,q.returncode,q.stdout,q.stderr)
report["pathControlsObserved"]=len(cases);save();print(json.dumps(report))
