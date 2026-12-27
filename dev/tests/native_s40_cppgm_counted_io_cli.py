#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native counted phase and batch fixture, then independent original entry."""
import argparse,json,os,re,select,struct,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
for k in ("compiler","source-root","directory"):p.add_argument("--"+k,type=Path,required=True)
p.add_argument("--original-after",type=Path)
a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;root=a.source_root.resolve(strict=True)
assert sdk.name=="installed-g1-cp144-grouped-final-admission-runtime" and driver.stat().st_size==37768272
out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
env={**os.environ,"LC_ALL":"C","NO_COLOR":"1","PATH":str(driver.parent)}
for k in ("CX_CXX","CX_SCANNER","GCC_EXEC_PREFIX","COMPILER_PATH","CPATH","C_INCLUDE_PATH","CPLUS_INCLUDE_PATH","LIBRARY_PATH","LD_LIBRARY_PATH"):env.pop(k,None)
base=[str(driver),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
      "--sysroot="+str(sdk/"sysroot"),"--sdk-component=freestanding-runtime","-ffreestanding","-O0",
      "-fno-strict-aliasing","-I"+str(root/"dev/src")]
report={"scope":"ordinary-native-cppgm-counted-io","selectedSdk":str(sdk),"compilerBytes":driver.stat().st_size,
        "actions":{},"wholeToolVerified":False,"strictClaim":False}
def save():(out/"observations.json").write_text(json.dumps(report,indent=2)+"\n")
def action(name,argv,input_data=None,compiler=False):
    start=time.monotonic_ns();trace=out/(name+".trace")
    command=["/usr/bin/strace","-f","-qq","-s","16384","-e","trace=execve,execveat,connect","-o",str(trace),*argv] if compiler else argv
    q=subprocess.run(command,cwd=out,env=env,input=input_data,capture_output=True,timeout=120)
    report["actions"][name]={"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,
        "stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr)}
    (out/(name+".stdout")).write_bytes(q.stdout);(out/(name+".stderr")).write_bytes(q.stderr);save()
    if compiler:
        tr=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',tr)==[str(driver)] and "execveat(" not in tr and "connect(" not in tr
    return q
def compile_source(src,flags,required):
    obj=out/"actual.obj";typed=out/"typed.json";deps=out/"dependencies.json";diag=out/"diagnostics.json"
    q=action("compile",[*base,*flags,"--typed-facts="+str(typed),"--dependency-facts="+str(deps),"--diagnostic-facts="+str(diag),
        "-c",str(src),"-o",str(obj)],compiler=True)
    if q.returncode:
        assert not obj.exists();print(q.stderr.decode(errors="replace"));raise SystemExit(1)
    t,d,g=(json.loads(x.read_text()) for x in (typed,deps,diag))
    assert t["accepted"] and t["safety"]=="ordinary-native" and d["accepted"] and d["complete"] and g["accepted"] and g["complete"] and g["diagnosticCount"]==0
    with obj.open("rb") as f:h=f.read(64)
    assert h[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",h,16)==(1,62)
    assert d["objectBytes"]==obj.stat().st_size
    actual=set()
    for row in d["inputs"]:
        p=Path(row["path"]);s=p.stat();assert (s.st_dev,s.st_ino,s.st_size)==(row["device"],row["inode"],row["bytes"]);actual.add(p.resolve(strict=True))
    for path in (src,root/"dev/src/support/cppgm_counted_io.h",root/"dev/src/support/phase_duration_text.h",
        root/"sdk/runtime/include/cx/decimal_digits_core.hpp"):assert path in actual
    assert all(p.is_relative_to(root) or p.is_relative_to(sdk/"sysroot") for p in actual)
    raw=subprocess.run(["/usr/bin/readelf","-Ws","-rW","-SW",obj],check=True,capture_output=True,text=True).stdout
    (out/"physical-symbols.txt").write_text(raw)
    assert re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+"+re.escape(required)+r"$",raw,re.M)
    report["actions"]["compile"].update(objectBytes=obj.stat().st_size,actualStrongRole=required,
        namedPhysicalImports=sorted(set(re.findall(r"\bUND[ \t]+(\S+)[ \t]*$",raw,re.M))),
        inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"]);save();return obj
if a.original_after:
    prior=json.loads((a.original_after/"observations.json").read_text())
    assert prior["selectedSdk"]==str(sdk) and prior["fixtureObserved"]
    src=root/"dev/cppgm.cpp";assert src.stat().st_size==66629
    compile_source(src,["-Dmain=cxc_native_main"],"_Z15cxc_native_mainiPPc")
    report["originalDirectOnly"]=True;save();print(json.dumps(report));raise SystemExit(0)
obj=compile_source(root/"dev/tests/fixtures/native_cppgm_counted_io/main.cpp",[],"main")
image=out/"fixture";proof_path=out/"link.json"
q=action("link",[*base,"--linker=cxclinker","--link-facts",str(proof_path),str(obj),"-o",str(image)],compiler=True)
assert q.returncode==0
proof=json.loads(proof_path.read_text())["proof"];assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
report["imageBytes"]=image.stat().st_size;save()
expected=b"0\n-0\n1.25\n0.0001\n1e-05\n1e-06\n123456\n123456\n999998\n1e+06\n999999\n1e+06\n4.94066e-324\n1.79769e+308\n"
q=action("format",[str(image)],b"");assert q.returncode==42 and q.stdout==expected and not q.stderr
reply=b"EXIT_NOT_IMPLEMENTED\n"
for name,data,count in (("empty",b"",0),("empty-line",b"\n",1),("mixed",b"a\n\nb",3),("final-lf",b"a\nb\n",2),("raw",b"\0\xff",1)):
    (out/(name+".stdin")).write_bytes(data)
    q=action(name,[str(image),"batch"],data);assert q.returncode==42 and q.stdout==reply*count and not q.stderr
# A client must receive the first response before sending the next line.
start=time.monotonic_ns();q=subprocess.Popen([str(image),"batch"],cwd=out,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
try:
    q.stdin.write(b"first\n");q.stdin.flush()
    first=b""
    deadline=time.monotonic()+2
    while len(first)<len(reply):
        readable,_,_=select.select([q.stdout],[],[],max(0,deadline-time.monotonic()))
        assert readable,"response not delivered before EOF"
        chunk=os.read(q.stdout.fileno(),len(reply)-len(first));assert chunk
        first+=chunk
    assert first==reply
    q.stdin.write(b"\n");q.stdin.close();q.stdin=None
    tail,err=q.communicate(timeout=2)
    assert q.returncode==42 and tail==reply and not err
    (out/"interactive.stdout").write_bytes(first+tail);(out/"interactive.stderr").write_bytes(err)
    report["actions"]["interactive"]={"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start,"firstBeforeEof":True,"stdoutBytes":len(first+tail)}
    save()
finally:
    if q.poll() is None:q.kill();q.wait()
report["fixtureObserved"]=True;save();print(json.dumps(report))
