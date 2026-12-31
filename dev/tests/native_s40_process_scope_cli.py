#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native pinned sibling process and startup envp; only task-owned executables."""
import argparse,json,os,re,shutil,subprocess,tempfile,time
from pathlib import Path

def normalize_trace(raw):
    """Pair actual strace unfinished/resumed records by PID and syscall."""
    pending={};rows=[]
    for line in raw.splitlines():
        started=re.match(r"^(\d+)\s+(\w+)\((.*)<unfinished \.\.\.>$",line)
        if started:
            key=(started[1],started[2]);assert key not in pending,line
            pending[key]=line[:line.index("<unfinished ...>")].rstrip()
            continue
        resumed=re.match(r"^(\d+)\s+<\.\.\. (\w+) resumed>(.*)$",line)
        if resumed:
            key=(resumed[1],resumed[2]);assert key in pending,line
            rows.append(pending.pop(key)+resumed[3]);continue
        rows.append(line)
    assert not pending,pending
    return "\n".join(rows)

def observe_target_trace(raw):
    trace=normalize_trace(raw)
    rows={name:[ln for ln in trace.splitlines() if re.search(r"\b"+name+r"\(",ln)] for name in
          ("execveat","fork","wait4","openat","fstat","pread64","close","exit","exit_group","kill","getpid")}
    assert len(rows["fork"])==len(rows["wait4"])==len(rows["execveat"])==3,rows
    parent_line=next(ln for ln in trace.splitlines() if "execve(" in ln)
    parent_pid=int(parent_line.split()[0])
    spawned={int(re.search(r"= (\d+)$",row).group(1)) for row in rows["fork"]}
    assert all(int(row.split()[0])==parent_pid for row in rows["fork"])
    waits={int(re.search(r"wait4\((\d+),",row).group(1)):row for row in rows["wait4"]}
    assert set(waits)==spawned and len(spawned)==3
    for pid,row in waits.items():
        assert int(row.split()[0])==parent_pid and int(re.search(r"= (\d+)$",row).group(1))==pid
    expected={"normal":("./child.app","WEXITSTATUS(s) == 42"),
              "signal":("./child.app","WTERMSIG(s) == SIGTERM"),
              "truncated":("./truncated.app","WEXITSTATUS(s) == 127")}
    env_pointers=set();seen=set();signal_pid=None;truncated_pid=None
    for row in rows["execveat"]:
        pid=int(row.split()[0]);assert pid in waits
        key="truncated" if '"./truncated.app"' in row else "normal" if '"normal"' in row else "signal"
        path,status=expected[key];assert key not in seen;seen.add(key)
        assert f'"{path}"' in row and '"two words", "", "\\377"' in row and "AT_EMPTY_PATH" in row and status in waits[pid],row
        match=re.search(r"(0x[0-9a-f]+) /\* 3 vars \*/",row);assert match,row
        env_pointers.add(match[1])
        if key=="truncated":
            assert "ENOEXEC" in row;truncated_pid=pid
        else:
            assert re.search(r"= 0$",row)
            if key=="signal":signal_pid=pid
    assert seen==set(expected) and len(env_pointers)==1
    assert len(rows["kill"])==1 and int(rows["kill"][0].split()[0])==signal_pid and f"kill({signal_pid}, SIGTERM)" in rows["kill"][0]
    assert any(int(row.split()[0])==truncated_pid and "exit(127)" in row for row in rows["exit"])
    expected_opens={"./child.app":2,"./truncated.app":1,"./not-elf":1,"./linked-app":1,"./missing.app":1,"./not-executable":1}
    assert len(rows["openat"])==7
    for name,count in expected_opens.items():
        assert sum('"'+name+'"' in row for row in rows["openat"])==count
    assert all("O_NOFOLLOW" in row and "O_CLOEXEC" in row and "O_NONBLOCK" in row for row in rows["openat"])
    assert any('"./linked-app"' in row and "ELOOP" in row for row in rows["openat"])
    assert any('"./missing.app"' in row and "ENOENT" in row for row in rows["openat"])
    assert len(rows["fstat"])==5 and len(rows["pread64"])==4 and len(rows["close"])==5
    return rows,trace

def observe_saved(prior,evidence,driver,sdk,repo,fixture):
    """Read only exact prior real receipts; temporary target is gone."""
    start=time.monotonic()
    steps={"inspect":("inspect",0),"compile-child":("compile",0),
           "compile-native_process_linux":("compile",0),"compile-parent":("compile",0),
           "link-child":("link",0),"link-parent":("link",0),"target":("target",42)}
    retained=[]
    for label,(kind,rc) in steps.items():
        assert int((prior/(label+".exit")).read_text())==rc
        raw=(prior/(label+".trace")).read_text()
        invoked=re.findall(r'execve\("([^"]+)"',raw)
        if kind!="target":assert invoked==[str(driver)],(label,invoked)
        else:
            assert len(invoked)==1
            app=Path(invoked[0]);assert app.name=="parent.app" and app.parent.parent==prior and app.parent.name.startswith("native-process-")
        retained.append({"label":label,"kind":kind,"rc":rc,"trace":str(prior/(label+".trace"))})
    inspect=json.loads((prior/"inspect.stdout").read_text())
    assert inspect["accepted"] and inspect["root"]==str(sdk)
    roots={str(fixture/"child.cpp"):"child",str(repo/"sdk/runtime/native_process_linux.cpp"):"native_process_linux",
           str(fixture/"parent.cpp"):"parent"}
    objects=[]
    for source,label in roots.items():
        dep=json.loads((prior/(label+".dependencies.json")).read_text())
        assert dep["accepted"] and dep["source"]==source and dep["objectBytes"]>0
        objects.append({"source":source,"objectBytes":dep["objectBytes"],"dependencyFacts":str(prior/(label+".dependencies.json"))})
    provider=(prior/"native_process_linux.obj").read_bytes()
    assert provider[:6]==b"\x7fELF\x02\x01" and len(provider)==next(o["objectBytes"] for o in objects if o["source"].endswith("native_process_linux.cpp"))
    proofs={}
    for label in ("child","parent"):
        proof=json.loads((prior/(label+".link.json")).read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]>0
        proofs[label+"Link"]=proof
    assert (prior/"target.stdout").read_bytes()==(prior/"target.stderr").read_bytes()==b""
    rows,normalized=observe_target_trace((prior/"target.trace").read_text())
    (evidence/"target.normalized.trace").write_text(normalized)
    result={"scope":"direct-scoped-ordinary-native-process","status":"accepted-scoped-ordinary-native",
            "fullNativeStrictSelfBootstrapAccepted":False,"installedProcessComponent":False,
            "objects":objects,**proofs,"actualSyscalls":rows,
            "actualOutput":{"stdoutBytes":0,"stderrBytes":0,"ownedWaitCount":len(rows["wait4"])},
            "retainedActions":retained,"retainedWork":{"inspect":1,"compile":3,"link":2,"target":1},
            "observedWork":{"inspect":0,"compile":0,"link":0,"target":0},
            "priorTemporaryImagesUnavailable":True,"elapsedSeconds":time.monotonic()-start}
    (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--resume-observe",type=Path,help="Read only prior exact direct receipts; never rerun target or compiler")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    repo=Path(__file__).resolve().parents[2]
    fixture=Path(__file__).resolve().parent/"fixtures/native_process_scope"
    if a.resume_observe:return observe_saved(a.resume_observe.resolve(strict=True),evidence,driver,sdk,repo,fixture)
    child=fixture/"child.cpp";parent=fixture/"parent.cpp";provider=repo/"sdk/runtime/native_process_linux.cpp"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    # Only this controlled child environment is inherited by the actual
    # parent exercise; no unrelated ambient value in traces/receipts.
    target_env={"LC_ALL":"C","NO_COLOR":"1","CX_NATIVE_PROCESS_WITNESS":"owned-env"}
    start=time.monotonic();actions=[];objects=[]
    result={"scope":"direct-scoped-ordinary-native-process","fullNativeStrictSelfBootstrapAccepted":False,
            "installedProcessComponent":False,"objects":objects,"actions":actions}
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
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"],"inspect")
        assert q.returncode==0,q.stderr
        flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
               "--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        products={}
        # First real source validates the actual Native three-argument main.
        # If unavailable, report that exact blocker without substituting a
        # two-argument entry or synthesizing environment from pointers.
        for src in (child,provider,parent):
            label="compile-"+src.stem;obj=root/(src.stem+".obj");diag=evidence/(src.stem+".diagnostic.json");deps=evidence/(src.stem+".dependencies.json")
            q,_=run(label,[*flags,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(deps),"-c",src,"-o",obj],"compile")
            if q.returncode:
                assert not obj.exists()
                return finish("blocked",{"phase":"compile","source":str(src),"rc":q.returncode,"stderr":q.stderr.decode(errors="replace"),"newObjectAbsent":True})
            data=obj.read_bytes();assert data[:6]==b"\x7fELF\x02\x01" and int.from_bytes(data[16:18],"little")==1
            actual=json.loads(deps.read_text());assert actual["accepted"] and actual["objectBytes"]==len(data)
            products[src]=obj;objects.append({"source":str(src),"objectBytes":len(data),"dependencyFacts":str(deps)})
            if src==provider:
                shutil.copyfile(obj,evidence/"native_process_linux.obj")
                physical=subprocess.run(["readelf","-W","-h","-S","-s","-g","-r",str(obj)],cwd=root,env=env,capture_output=True,timeout=15)
                (evidence/"provider.elf.txt").write_bytes(physical.stdout);assert physical.returncode==0,physical.stderr
        for label,sources in (("child",[child]),("parent",[parent,provider])):
            app=root/(label+".app");facts=evidence/(label+".link.json")
            q,_=run("link-"+label,[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
                "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,
                *[products[src] for src in sources],"-o",app],"link")
            if q.returncode:
                assert not app.exists()
                return finish("blocked",{"phase":"link","unit":label,"rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
            proof=json.loads(facts.read_text())["proof"]
            assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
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
        return finish("accepted-scoped-ordinary-native")
if __name__=="__main__":raise SystemExit(main())
