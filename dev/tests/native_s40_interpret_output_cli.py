#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual production interpretation byte sink and selected Native output; no fake stream or full selfhost."""
import argparse,json,os,re,subprocess,tempfile,time
from pathlib import Path

QUOTE=b'"'+b'\\"'+b'\\\\'+b'\\n\\r\\t\\u0000\\u0001\\u001f'+bytes((127,128,255))+b'Z"'
EXPECTED_OUT=b'Source: input.cpp\nLowIR: tmp/program-0.lowir\n"plain"\n'+QUOTE+b'\ncount:18446744073709551615\n'
EXPECTED_ERR=b'Unsupported input plan: bad\0detail\n'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--resume-inspect",type=Path,help="Retain exact prior same-SDK actual inspection receipts")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    repo=Path(__file__).resolve().parents[2]
    source=Path(__file__).resolve().parent/"fixtures/native_interpret_output/main.cpp"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    actions=[];start=time.monotonic()
    result={"scope":"direct-scoped-ordinary-native-interpret-output","fullNativeStrictSelfBootstrapAccepted":False,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-interpret-output-",dir=evidence) as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,trace_set="execve"):
            trace=evidence/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
                             cwd=root,env=env,capture_output=True,timeout=180,umask=0o077)
            for suffix,value in ((".stdout",r.stdout),(".stderr",r.stderr),(".exit",str(r.returncode).encode())):
                (evidence/(label+suffix)).write_bytes(value)
            raw=trace.read_text()
            actions.append({"step":label,"kind":kind,"rc":r.returncode,"elapsedSeconds":time.monotonic()-before})
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])],(label,raw)
            return r,raw
        def finish(status,blocked=None):
            result["status"]=status
            if blocked is not None:result["blockedAt"]=blocked
            result["elapsedSeconds"]=time.monotonic()-start
            result["observedWork"]={k:sum(x["kind"]==k for x in actions) for k in ("inspect","compile","link","target")}
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        command=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"]
        if a.resume_inspect:
            prior=a.resume_inspect.resolve(strict=True)
            for suffix in (".stdout",".stderr",".exit",".trace"):
                (evidence/("retained-inspect"+suffix)).write_bytes((prior/("inspect"+suffix)).read_bytes())
            trace=(prior/"inspect.trace").read_text()
            assert re.findall(r'execve\("([^"]+)"',trace)==[str(driver)]
            assert json.dumps(list(map(str,command))) in trace and int((prior/"inspect.exit").read_text())==0
            report=json.loads((prior/"inspect.stdout").read_text())
            assert report["accepted"] and report["root"]==str(sdk)
            result["retainedInspectReceipt"]=str(prior/"inspect.stdout")
        else:
            q,_=run("inspect",command,"inspect")
            assert q.returncode==0,q.stderr
            report=json.loads(q.stdout)
        assert all("freestanding-"+key in report["selectedComponents"] for key in ("string","vector","output"))
        obj=root/"interpret-output.obj";dep=evidence/"dependencies.json";diag=evidence/"diagnostic.json"
        flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
               "--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        q,_=run("compile",[*flags,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(dep),"-c",source,"-o",obj],"compile")
        if q.returncode:
            assert not obj.exists()
            return finish("blocked",{"phase":"compile","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
        actual=json.loads(dep.read_text());assert actual["accepted"] and actual["objectBytes"]==len(data)
        paths={Path(row["path"]).resolve(strict=True) for row in actual["inputs"]}
        assert {source,repo/"dev/cxc_interpret_output.h",repo/"dev/src/support/quoted_byte_runs.h",repo/"dev/src/support/byte_output.h"}<=paths
        assert all(path.is_relative_to(sdk) or path in {source,repo/"dev/cxc_interpret_output.h",repo/"dev/src/support/quoted_byte_runs.h",repo/"dev/src/support/byte_output.h"} for path in paths),paths
        assert any(path.name=="native_output.hpp" and path.is_relative_to(sdk) for path in paths)
        result["objectBytes"]=len(data);result["actualInputCount"]=len(paths)
        app=root/"interpret-output.app";facts=evidence/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
                         "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,obj,"-o",app],"link")
        if q.returncode:
            assert not app.exists()
            return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkOutputMembersDecoded"]==proof["sdkOutputMembersSelected"]==1
        result["link"]=proof
        untouched=root/"read-only.bin";untouched.write_bytes(b"task-owned input")
        q,trace=run("target",[app],"target","execve,openat,write,close,mmap,munmap")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==EXPECTED_OUT and q.stderr==EXPECTED_ERR,(q.stdout,q.stderr)
        assert untouched.read_bytes()==b"task-owned input"
        rows={name:[ln for ln in trace.splitlines() if re.search(r"\b"+name+r"\(",ln)] for name in ("openat","write","close","mmap","munmap")}
        assert any('"read-only.bin"' in line and "O_RDONLY" in line for line in rows["openat"])
        result["actualSyscalls"]=rows
        result["actualOutput"]={"stdoutBytes":len(q.stdout),"stderrBytes":len(q.stderr),"readOnlyInputUnchanged":True}
        return finish("accepted-scoped-ordinary-native")
if __name__=="__main__":raise SystemExit(main())
