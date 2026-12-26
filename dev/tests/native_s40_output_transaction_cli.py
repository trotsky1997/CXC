#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native production output transaction, typed FILE ownership, atomic scoped publish."""
import argparse,json,os,re,stat,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_output_transaction_scope/main.cpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);work=out/"owned";work.mkdir()
    (work/"target.bin").write_bytes(b"OLD");(work/"link.bin").symlink_to("target.bin");(work/"directory").mkdir()
    os.mkfifo(work/"pipe",0o600)
    foreign=work/".cxc-output-ABC123";foreign.mkdir();(foreign/"payload").symlink_to("../target.bin")
    start=time.monotonic();events=[]
    sdk_header=sdk/"sysroot/usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp"
    owned_header=repo/"sdk/runtime/include/cx/native_platform_linux.hpp"
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def run(label,args,status,trace_set="execve",cwd=out):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
           cwd=cwd,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,umask=0o077)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2));raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    objs=[]
    if not a.installed:
        provider=out/"platform.obj";dep=out/"provider.dependencies.json"
        run("provider",[*flags,"-fno-exceptions","--dependency-facts="+str(dep),"-c",repo/"sdk/runtime/native_platform_linux.cpp","-o",provider],0)
        d=json.loads(dep.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
        assert d["accepted"] and d["objectBytes"]==provider.stat().st_size and owned_header in paths
        physical=subprocess.run(["/usr/bin/readelf","-W","-h","-S","-s","-r","-g",str(provider)],capture_output=True,check=True)
        (out/"provider.elf.txt").write_bytes(physical.stdout);objs.append(provider)
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cx/native_platform_linux.hpp").symlink_to(owned_header);flags+=["-I",overlay]
    obj=out/"consumer.obj";dep=out/"consumer.dependencies.json";diag=out/"consumer.diagnostic.json"
    run("compile",[*flags,"--dependency-facts="+str(dep),"--diagnostic-facts="+str(diag),"-c",source,"-o",obj],0)
    d=json.loads(dep.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    expected=sdk_header if a.installed else owned_header
    tx=repo/"dev/src/driver/native_output_transaction.h"
    assert {source,tx,expected}<=paths
    exe=out/"transaction.app";facts=out/"link.json"
    run("link",[*flags,*objs,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkPlatformMembersDecoded"]==1
    assert proof["sdkPlatformMembersSelected"]==(1 if a.installed else 0)
    assert proof["sdkOutputMembersSelected"]==1 and proof["sdkCstdlibMembersSelected"]>=1
    raw,q=run("target",[exe],42,"execve,openat,newfstatat,renameat,unlinkat,mkdirat,getrandom,close,read,write",work)
    assert not q.stdout and not q.stderr
    assert (work/"target.bin").read_bytes()==b"A\0B\n" and (work/"new.bin").read_bytes()==b"EXTERNAL"
    assert (work/"link.bin").is_symlink() and os.readlink(work/"link.bin")=="target.bin"
    assert stat.S_ISFIFO((work/"pipe").lstat().st_mode) and (work/"directory").is_dir()
    assert (foreign/"payload").is_symlink() and os.readlink(foreign/"payload")=="../target.bin"
    assert not (work/"absent").exists() and list(work.glob(".cxc-output-*"))==[foreign]
    rows={k:[ln for ln in raw.splitlines() if re.search(r"\b"+k+r"\(",ln)]
          for k in ("renameat","newfstatat","mkdirat","unlinkat","openat","getrandom","read","write","close")}
    assert len(rows["renameat"])==2 and all(re.search(r"=\s*0$",ln) for ln in rows["renameat"])
    assert any('"absent/' in ln and "ENOENT" in ln for ln in rows["mkdirat"])
    assert any("AT_SYMLINK_NOFOLLOW" in ln and '"link.bin"' in ln for ln in rows["newfstatat"])
    result={"scope":"actual-native-output-transaction","installed":a.installed,"actions":events,
            "providerBytes":objs[0].stat().st_size if objs else 0,"consumerBytes":obj.stat().st_size,
            "actualInputs":len(paths),"link":proof,"syscalls":{k:len(v) for k,v in rows.items()},
            "existingFinalBytes":4,"newBytes":8,"ownedStagingRemaining":0,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
