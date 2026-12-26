#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Affected existing S35 pinned process provider only, using already installed real system SDK."""
import argparse,json,os,re,subprocess,tempfile,time
from pathlib import Path
from native_s40_process_scope_cli import normalize_trace

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    fixture=Path(__file__).resolve().parent/"fixtures/native_system_foundation"
    actions=[];start=time.monotonic();env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    links={};objects={}
    with tempfile.TemporaryDirectory(prefix="affected-system-",dir=evidence) as tmp:
        root=Path(tmp).resolve();(root/"linked").symlink_to("result")
        def run(label,argv,expected,trace_set="execve",actual_env=None):
            trace=evidence/(label+".trace");t=time.monotonic()
            proc=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
                            cwd=root,env=env if actual_env is None else actual_env,capture_output=True,timeout=120,umask=0o077)
            for suffix,raw in ((".stdout",proc.stdout),(".stderr",proc.stderr),(".exit",str(proc.returncode).encode())):
                (evidence/(label+suffix)).write_bytes(raw)
            actions.append({"step":label,"rc":proc.returncode,"elapsedSeconds":time.monotonic()-t})
            raw=trace.read_text()
            assert proc.returncode==expected,(label,proc.returncode,proc.stderr)
            assert re.findall(r'execve\("([^"]+)"',raw)==[str(argv[0])]
            return proc,raw
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","system"],0)
        report=json.loads(q.stdout);assert report["selectedComponents"]==["core","system"]
        base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",
              "--sysroot="+str(sdk/"sysroot"),"--sdk-component=system"]
        for name in ("child","parent"):
            obj=root/(name+".obj");src=fixture/(name+".cpp");app=root/name
            run(name+"-compile",[*base,"-c",src,"-o",obj],0)
            objects[name]=obj.stat().st_size
            facts=evidence/(name+".link.json")
            run(name+"-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",app],0)
            proof=json.loads(facts.read_text())["proof"]
            assert proof["accepted"] and proof["validatedImage"] and proof["sdkSystemMembersDecoded"]==proof["sdkSystemMembersSelected"]==1
            links[name]=proof
        q,raw=run("actual-parent",[root/"parent"],42,"execve,execveat,fork,wait4,openat,fstat,pread64,close,kill",
                  {"LC_ALL":"C","PARENT_ONLY":"not inherited"})
        assert q.stdout==q.stderr==b"" and not (root/"temporary").exists() and not (root/"result").exists() and (root/"linked").is_symlink()
        trace=normalize_trace(raw);(evidence/"target.normalized.trace").write_text(trace)
        launched=[row for row in trace.splitlines() if re.search(r"\bexecveat\(",row)]
        assert len(launched)==2 and all('"child", "literal"' in row and "AT_EMPTY_PATH" in row for row in launched),launched
        owned={int(row.split()[0]) for row in launched}
        waits=[row for row in trace.splitlines() if re.search(r"\bwait4\(",row)]
        assert all(int(re.search(r"wait4\((\d+),",row).group(1)) in owned for row in waits)
        assert all(any(re.search(r"= "+str(pid)+r"$",row) for row in waits) for pid in owned)
        result={"status":"accepted-affected-existing-system","fullNativeStrictSelfBootstrapAccepted":False,
                "objects":objects,"links":links,"ownedChildren":len(owned),"actualPinnedExecCalls":len(launched),
                "actualWaitCalls":len(waits),"actions":actions,"elapsedSeconds":time.monotonic()-start}
        (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
