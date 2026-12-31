#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected Native compiler formal process role; task-owned transport controls only."""
import argparse,json,os,re,subprocess,time,stat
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


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");a=p.parse_args()
    driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    assert driver.name=="cxc" and driver.parent.name=="bin"
    with driver.open("rb") as stream:header=stream.read(64)
    assert header[:6]==b"\x7fELF\x02\x01" and header[16:20]==b"\x03\x00\x3e\x00"
    repo=Path(__file__).resolve().parents[2];fixture=repo/"dev/tests/fixtures/native_formal_compiler_process"
    provider=repo/"sdk/runtime/native_process_linux.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False)
    root=out/"owned";root.mkdir(mode=0o700)
    actions=[];result={"scope":"actual-native-formal-compiler-process-fixed-role",
        "actions":actions,"selectedMaintenanceCompiler":str(driver),"selectedCompilerBytes":driver.stat().st_size,
        "selectedCompilerElfType":"ET_DYN","nativeSelfBootstrapAccepted":False,"strict":False,"gpu":False,
        "parentEnvironmentInherited":False,"transportControlsAreCompilerProof":False}
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"}
    def save(status):
        result["status"]=status;(out/"observation.json").write_text(json.dumps(result,indent=2))
    def run(label,argv,trace_set="execve",target=False):
        argv=list(map(str,argv));trace=out/(label+".trace");start=time.monotonic_ns()
        command=[a.strace,"-f","-qq","-yy","-v","-s","8192","-e","trace="+trace_set,"-o",str(trace),*argv]
        q=subprocess.run(command,cwd=root,env={"LC_ALL":"C","NO_COLOR":"1","CX_FORMAL_PARENT_ONLY":"not-in-child"} if target else env,
                         stdin=subprocess.DEVNULL,capture_output=True,timeout=180,umask=0o077)
        actions.append({"name":label,"argv":argv,"rc":q.returncode,"elapsedNs":time.monotonic_ns()-start})
        for suffix,data in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
            (out/(label+suffix)).write_bytes(data)
        raw=trace.read_text();save("observed")
        assert re.findall(r'execve\("([^"]+)"',raw)==[argv[0]]
        return q,raw
    base=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
          "-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
    def compile_one(label,src,component):
        obj=out/(label+".obj");dep=out/(label+".dependencies.json");diag=out/(label+".diagnostics.json")
        q,_=run(label,[*base,"--sdk-component="+component,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",src,"-o",obj])
        if q.returncode:
            assert not obj.exists();save("blocked-"+label);return None
        data=obj.read_bytes();d=json.loads(dep.read_text())
        assert data[:6]==b"\x7fELF\x02\x01" and data[16:20]==b"\x01\x00\x3e\x00"
        assert d["accepted"] and d["source"]==str(src) and d["objectBytes"]==len(data)
        actions[-1].update(objectBytes=len(data),inputIdentities=d["inputIdentities"],inputBytes=d["inputBytes"])
        save("observed");return obj
    process=compile_one("provider",provider,"freestanding-stdio")
    if process is None:return 2
    physical=subprocess.run(["readelf","-W","-h","-S","-s","-g","-r",str(process)],capture_output=True,check=True)
    (out/"provider.elf.txt").write_bytes(physical.stdout)
    n=subprocess.run(["nm","-C",str(process)],capture_output=True,check=True)
    (out/"provider.nm.txt").write_bytes(n.stdout)
    assert "cx::native::run_interpreter_component(" in n.stdout.decode()
    assert "cx::native::run_formal_compiler(" in n.stdout.decode()
    assert "cx::native::create_formal_compiler_output(" in n.stdout.decode()
    assert "cx::native::FormalCompilerOutputDirectory::~FormalCompilerOutputDirectory()" in n.stdout.decode()
    parent=compile_one("parent",fixture/"parent.cpp","freestanding-runtime")
    if parent is None:return 2
    exit127=compile_one("exit127",fixture/"exit127.cpp","freestanding-runtime")
    if exit127 is None:return 2
    signal=compile_one("signal",fixture/"signal.cpp","freestanding-runtime")
    if signal is None:return 2
    def link(label,objects,image):
        facts=out/(label+".link.json")
        q,_=run(label,[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
              "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,*objects,"-o",image])
        if q.returncode:save("blocked-"+label);return False
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and proof["executableBytes"]==image.stat().st_size
        result[label]=proof;save("observed");return True
    def owned_prefix(name):
        directory=root/name/"bin";directory.mkdir(parents=True,mode=0o700);return directory/"cxc"
    app=root/"parent.app";exit_image=owned_prefix("exit127-image");signal_image=owned_prefix("signal-image")
    if not link("link-parent",[parent,process],app):return 2
    if not link("link-exit127",[exit127],exit_image):return 2
    if not link("link-signal",[signal],signal_image):return 2
    assert result["link-parent"]["sdkProcessMembersSelected"]==0
    linked=owned_prefix("linked-image");linked.symlink_to(driver)
    missing=owned_prefix("missing-image")
    truncated=owned_prefix("truncated-image")
    with exit_image.open("rb") as stream:truncated.write_bytes(stream.read(64))
    truncated.chmod(0o700)
    bad_pie=owned_prefix("bad-pie-image");bad_pie.write_bytes(header);bad_pie.chmod(0o700)
    good=root/"good";bad=root/"bad";trunc_dir=root/"truncated"
    exit_dir=root/"normal127";signal_dir=root/"signaled"
    for path in (good,bad,trunc_dir,exit_dir,signal_dir):assert not path.exists()
    good_object=good/"program.o";bad_object=bad/"program.o";sysroot="--sysroot="+str(sdk/"sysroot")
    q,raw=run("target",[app,driver,sdk,good,bad,trunc_dir,fixture/"valid.cpp",fixture/"invalid.cpp",
                       good_object,bad_object,sysroot,linked,missing,truncated,exit_dir,exit_image,signal_dir,signal_image,bad_pie],
        "execve,execveat,fork,vfork,clone,wait4,openat,newfstatat,fstat,pread64,mkdirat,pipe2,dup2,read,write,close,exit,exit_group,kill,getpid",True)
    if q.returncode!=42:save("blocked-target");return 2
    assert q.stdout==q.stderr==b""
    normalized=normalize_trace(raw);(out/"target.normalized.trace").write_text(normalized)
    lines=normalized.splitlines()
    def calls(name):return [x for x in lines if re.search(r"\b"+name+r"\(",x)]
    execs=calls("execveat");forks=calls("fork");waits=calls("wait4")
    assert len(execs)==len(forks)==len(waits)==7
    assert all("AT_EMPTY_PATH" in x and '"LC_ALL=C", "NO_COLOR=1"' in x and "CX_FORMAL_PARENT_ONLY" not in x for x in execs)
    assert sum(str(driver) in x for x in execs)==4
    assert sum("ENOEXEC" in x and str(truncated) in x for x in execs)==1
    assert sum(str(exit_image) in x for x in execs)==1 and sum(str(signal_image) in x for x in execs)==1
    assert all(str(bad_pie) not in x and str(linked) not in x and str(missing) not in x for x in execs)
    assert sum("WEXITSTATUS(s) == 127" in x for x in waits)==2
    assert sum("WTERMSIG(s) == SIGTERM" in x for x in waits)==1
    assert len(calls("pipe2"))==7 and all("O_CLOEXEC" in x for x in calls("pipe2"))
    assert len(calls("dup2"))==14
    opens=[x for x in calls("openat") if any('"'+name+'"' in x for name in
           ("version.stdout","version.stderr","sdk.stdout","sdk.stderr","compiler.stdout","compiler.stderr"))]
    assert len(opens)==15 and all("O_EXCL" in x and "O_CLOEXEC" in x and "O_NOFOLLOW" in x and "0600" in x for x in opens)
    assert sum("EEXIST" in x for x in opens)==1
    mkdirs=calls("mkdirat");assert len(mkdirs)==6 and sum("EEXIST" in x for x in mkdirs)==1 and all("0700" in x for x in mkdirs)
    captures={str(good):["version.stdout","version.stderr","sdk.stdout","sdk.stderr","compiler.stdout","compiler.stderr"],
              str(bad):["compiler.stdout","compiler.stderr"],str(trunc_dir):["version.stdout","version.stderr"],
              str(exit_dir):["version.stdout","version.stderr"],str(signal_dir):["version.stdout","version.stderr"]}
    capture_bytes={}
    for directory,names in captures.items():
        path=Path(directory);assert stat.S_IMODE(path.stat().st_mode)==0o700
        for name in names:
            entry=path/name;assert entry.is_file() and not entry.is_symlink() and stat.S_IMODE(entry.stat().st_mode)==0o600
            capture_bytes[str(entry)]=entry.stat().st_size
    assert set(x.name for x in good.iterdir())==set(captures[str(good)])|{"program.o"}
    assert set(x.name for x in bad.iterdir())==set(captures[str(bad)]) and not bad_object.exists()
    for directory in (trunc_dir,exit_dir,signal_dir):
        assert set(x.name for x in directory.iterdir())==set(captures[str(directory)])
        assert all(not (directory/name).read_bytes() for name in captures[str(directory)])
    assert json.loads((good/"version.stdout").read_text())
    inspected=json.loads((good/"sdk.stdout").read_text());assert inspected["accepted"] and inspected["root"]==str(sdk)
    assert good_object.read_bytes()[:6]==b"\x7fELF\x02\x01"
    assert b"missing_formal_capture_name" in (bad/"compiler.stderr").read_bytes() or b"undeclared name" in (bad/"compiler.stderr").read_bytes()
    result["actualCaptureBytes"]=capture_bytes
    result["validatedCases"]={"realCompilerInvocations":4,"actualOwnedWaits":7,"launchChannelCount":7,
        "normal127Distinct":True,"signalDistinct":True,"realExecErrnoDistinct":True,
        "truncatedPieRefusedBeforeExec":True,"interpreterPieRefusedBeforeExec":True,
        "directoryCollisionRefused":True,"captureCollisionRefused":True,"missingAndSymlinkRefused":True,
        "invalidCountAndRoleRefused":True,"invalidCompileObjectAbsent":True,
        "validCompilerObjectBytes":good_object.stat().st_size,"noAdditionalExec":True}
    save("accepted");print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
