#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native pinned sibling process SDK; only task-owned executables."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

from native_s40_process_scope_cli import observe_target_trace

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_process_scope"
    child=fixture/"child.cpp";parent=fixture.with_name("native_selected_process")/"parent.cpp"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    # Only this controlled child environment is inherited by the actual
    # parent exercise; no unrelated ambient value in traces/receipts.
    target_env={"LC_ALL":"C","NO_COLOR":"1","CX_NATIVE_PROCESS_WITNESS":"owned-env"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"selected-scoped-ordinary-native-process","fullNativeStrictSelfBootstrapAccepted":False,
            "installedProcessComponent":True,"objects":objects,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-process-",dir=evidence) as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,trace_set="execve",actual_env=None):
            trace=evidence/(label+".trace");before=time.monotonic()
            r=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
                             cwd=root,env=env if actual_env is None else actual_env,capture_output=True,timeout=180,umask=0o077)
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
            result["observedWork"]={k:sum(row["kind"]==k for row in actions) for k in ("inspect","compile","link","target")}
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted-scoped-ordinary-native" else 2
        components=["core","freestanding-errno","freestanding-stdio","freestanding-headers","freestanding-cstdlib",
                    "freestanding-output","freestanding-string","freestanding-functional","freestanding-vector","freestanding-platform",
                    "freestanding-process","freestanding-memory"]
        for label,component,expected in (("default",None,["core"]),("stdio","freestanding-stdio",["core","freestanding-errno","freestanding-stdio"]),
                                         ("combined","freestanding-runtime",components)):
            argv=[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json"]
            if component:argv+=["--component",component]
            q,_=run("inspect-"+label,argv,"inspect")
            assert q.returncode==0,q.stderr
            report=json.loads(q.stdout);assert report["selectedComponents"]==expected
            work=report["work"]
            if label!="combined":
                for prefix in ("process","memory"):
                    assert "freestanding-"+prefix not in report["components"]
                    assert all(work[prefix+k]==0 for k in ("HeaderFiles","HeaderBytes","ArchiveBytes","ArchiveMembers"))
            else:
                selected=report["components"]["freestanding-process"]
                assert selected["available"] and selected["kind"]=="native-freestanding-pinned-process-runtime"
                assert selected["scope"]=="native-pinned-sibling-process-v1"
                header=Path(selected["includePath"])/"cx/native_process_linux.hpp"
                archive=Path(selected["archive"])
                assert header.is_file() and header.is_relative_to(sdk) and archive.is_relative_to(sdk)
                assert selected["headerFiles"]==work["processHeaderFiles"]==1
                assert selected["headerExtentBytes"]==header.stat().st_size and work["processHeaderBytes"]==0
                assert selected["archiveBytes"]==work["processArchiveBytes"]==archive.stat().st_size
                assert selected["archiveMembers"]==work["processArchiveMembers"]==1
                result["selectedProcess"]=selected
                memory=report["components"]["freestanding-memory"]
                assert memory["available"] and memory["kind"]=="native-freestanding-allocation-runtime"
                assert memory["scope"]=="native-selected-allocation-v1"
                memory_root=Path(memory["includePath"])
                memory_headers=[memory_root/name for name in ("memory","cx/native_allocator.hpp","cx/native_unique_ptr.hpp","forward_list","cx/forward_list.hpp","cx/linked_container.hpp")]
                assert all(path.is_file() and path.is_relative_to(sdk) for path in memory_headers)
                assert memory["headerFiles"]==work["memoryHeaderFiles"]==len(memory_headers)
                assert memory["headerExtentBytes"]==sum(path.stat().st_size for path in memory_headers)
                assert work["memoryHeaderBytes"]==0 and memory["archiveBytes"]==work["memoryArchiveBytes"]==Path(memory["archive"]).stat().st_size
                assert memory["archiveMembers"]==work["memoryArchiveMembers"]==1
                result["selectedMemory"]=memory
        flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
               "--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        products={}
        # First real source validates the actual Native three-argument main.
        # If unavailable, report that exact blocker without substituting a
        # two-argument entry or synthesizing environment from pointers.
        for src in (child,parent):
            label="compile-"+src.stem;obj=root/(src.stem+".obj");diag=evidence/(src.stem+".diagnostic.json");deps=evidence/(src.stem+".dependencies.json")
            q,_=run(label,[*flags,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",src,"-o",obj],"compile")
            if q.returncode:
                assert not obj.exists()
                return finish("blocked",{"phase":"compile","source":str(src),"rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newObjectAbsent":True})
            data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            actual=json.loads(deps.read_text());assert actual["accepted"] and actual["objectBytes"]==len(data)
            products[src]=obj;objects.append({"source":str(src),"objectBytes":len(data),"dependencyFacts":str(deps)})
            if src==parent:
                paths={Path(row["path"]).resolve(strict=True) for row in actual["inputs"]}
                assert header in paths and src in paths
                assert all(path==src or path.is_relative_to(sdk) for path in paths),paths
        for label,sources in (("child",[child]),("parent",[parent])):
            app=root/(label+".app");facts=evidence/(label+".link.json")
            q,_=run("link-"+label,[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
                "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,
                *[products[src] for src in sources],"-o",app],"link")
            if q.returncode:
                assert not app.exists()
                return finish("blocked",{"phase":"link","unit":label,"rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
            proof=json.loads(facts.read_text())["proof"]
            assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
            assert proof["sdkProcessMembersDecoded"]==1 and proof["sdkProcessMembersSelected"]==(1 if label=="parent" else 0)
            result[label+"Link"]=proof
        actual_child=(root/"child.app").read_bytes()
        assert actual_child[:6]==b"\x7fELF\x02\x01" and actual_child[16:20]==b"\x02\x00\x3e\x00"
        (root/"truncated.app").write_bytes(actual_child[:64]);(root/"truncated.app").chmod(0o700)
        (root/"not-elf").write_bytes(b"task-owned explicitly unsupported image\n");(root/"not-elf").chmod(0o700)
        (root/"linked-app").symlink_to("child.app")
        (root/"not-executable").write_bytes(actual_child);(root/"not-executable").chmod(0o600)
        q,trace=run("target",[root/"parent.app"],"target","execve,execveat,fork,vfork,clone,wait4,openat,fstat,pread64,close,exit,exit_group,kill,getpid",target_env)
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==q.stderr==b"" and (root/"child.app").read_bytes()==actual_child
        assert (root/"truncated.app").read_bytes()==actual_child[:64] and (root/"not-executable").read_bytes()==actual_child
        rows,normalized=observe_target_trace(trace)
        (evidence/"target.normalized.trace").write_text(normalized)
        result["actualSyscalls"]=rows
        result["actualOutput"]={"stdoutBytes":0,"stderrBytes":0,"ownedChildImageUnchanged":True,"ownedWaitCount":len(rows["wait4"])}
        before={p:p.read_bytes() for p in (*products.values(),root/"child.app",root/"parent.app",evidence/"child.link.json",evidence/"parent.link.json")}
        negatives=[]
        for label,src,cflags in (
            ("unselected-process",parent,[f if f!="--sdk-component=freestanding-runtime" else "--sdk-component=freestanding-stdio" for f in flags]),
            ("unsupported-wait",parent.with_name("unsupported.cpp"),flags)):
            bad=root/(label+".obj");diag=evidence/(label+".diagnostic.json")
            rejected,_=run(label,[*cflags,"--diagnostic-facts="+str(diag),"-c",src,"-o",bad],"compile")
            assert rejected.returncode!=0 and not bad.exists()
            actual=json.loads(diag.read_text());assert not actual["accepted"] and actual["diagnostics"]
            assert any(d.get("stage")=="preprocess" and d.get("message")=="include file not found" and
                       d.get("location",{}).get("file")==str(src) and d.get("location",{}).get("line")==2 for d in actual["diagnostics"]),actual
            assert all(p.read_bytes()==v for p,v in before.items())
            negatives.append({"label":label,"diagnostic":actual,"newObjectAbsent":True,"priorUnchanged":True})
        result["negativeControls"]=negatives
        return finish("accepted-scoped-ordinary-native")
if __name__=="__main__":raise SystemExit(main())
