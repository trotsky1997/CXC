#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual read-only Native stack limit and production byte budget. Child-only lower control."""
import argparse,json,os,re,resource,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--installed",action="store_true")
    p.add_argument("--resume-provider",type=Path,help="retain prior successful exact provider artifact after consumer include-root refusal")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    repo=Path(__file__).resolve().parents[2];source=Path(__file__).resolve().parent/"fixtures/native_stack_soft_limit/main.cpp"
    production=repo/"dev/src/support/stack_budget.h"
    header=repo/"sdk/runtime/include/cx/native_platform_linux.hpp"
    installed=sdk/"sysroot/usr/lib/cxc/freestanding-platform/include/cx/native_platform_linux.hpp"
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    parent=resource.getrlimit(resource.RLIMIT_STACK)
    flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
           "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++"]
    def run(label,args,status,trace_set="execve",child_limit=None):
        trace=out/(label+".trace");t=time.monotonic()
        def lower():
            current,hard=resource.getrlimit(resource.RLIMIT_STACK)
            assert current==resource.RLIM_INFINITY or child_limit<current
            assert hard==resource.RLIM_INFINITY or child_limit<=hard
            # Child strace/task only: never raise soft or change hard/parent.
            resource.setrlimit(resource.RLIMIT_STACK,(child_limit,hard))
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180,
            preexec_fn=lower if child_limit is not None else None)
        events.append({"label":label,"rc":q.returncode,"argv":list(map(str,args)),"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2));raw=trace.read_text()
        assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==status,(label,q.returncode,q.stderr)
        return raw,q
    objs=[]
    if a.resume_provider:
        assert not a.installed
        prior=a.resume_provider.resolve(strict=True)
        previous=json.loads((prior/"events.json").read_text())
        assert [(x["label"],x["rc"]) for x in previous]==[("provider",0),("compile",1)]
        assert str(driver)==previous[0]["argv"][0] and str(driver)==previous[1]["argv"][0]
        assert "stack_budget.h:8:2: include file not found" in (prior/"compile.stderr").read_text()
        provider=prior/"platform.obj";d=json.loads((prior/"provider.dependencies.json").read_text())
        assert d["accepted"] and d["objectBytes"]==provider.stat().st_size and header in {Path(x["path"]).resolve() for x in d["inputs"]}
        assert (prior/"provider.elf.txt").is_file() and not (prior/"budget.obj").exists()
        objs.append(provider)
    elif not a.installed:
        provider=out/"platform.obj";deps=out/"provider.dependencies.json"
        run("provider",[*flags,"-fno-exceptions","--dependency-facts="+str(deps),"-c",repo/"sdk/runtime/native_platform_linux.cpp","-o",provider],0)
        d=json.loads(deps.read_text());assert d["accepted"] and d["objectBytes"]==provider.stat().st_size
        assert header in {Path(x["path"]).resolve() for x in d["inputs"]}
        physical=subprocess.run(["/usr/bin/readelf","-W","-h","-S","-s","-r","-g",str(provider)],capture_output=True,check=True)
        (out/"provider.elf.txt").write_bytes(physical.stdout);objs.append(provider)
    if not a.installed:
        overlay=out/"overlay";(overlay/"cx").mkdir(parents=True)
        (overlay/"cx/native_platform_linux.hpp").symlink_to(header);flags+=["-I",overlay]
    # The real production include spelling support/stack_distance.h is relative to dev/src.
    flags+=["-I",repo/"dev/src"]
    obj=out/"budget.obj";deps=out/"consumer.dependencies.json"
    run("compile",[*flags,"--dependency-facts="+str(deps),"-c",source,"-o",obj],0)
    d=json.loads(deps.read_text());paths={Path(x["path"]).resolve() for x in d["inputs"]}
    expected=installed if a.installed else header
    assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
    assert {source,production,repo/"dev/src/support/stack_distance.h",expected}<=paths
    exe=out/"budget.app";facts=out/"link.json"
    run("link",[*flags,*objs,obj,"--linker=cxclinker","--link-facts",facts,"-o",exe],0)
    proof=json.loads(facts.read_text())["proof"]
    assert proof["accepted"] and proof["validatedImage"] and proof["sdkPlatformMembersDecoded"]==1
    assert proof["sdkPlatformMembersSelected"]==(1 if a.installed else 0)
    assert proof["sdkOutputMembersSelected"]==1
    targets=[]
    def target(label,soft,child_limit=None):
        raw,q=run(label,[exe],42,"execve,prlimit64,setrlimit",child_limit)
        actual=re.fullmatch(rb"stack (\d+) (\d+)\n",q.stdout)
        assert actual and not q.stderr
        wanted=(1<<64)-1 if soft==resource.RLIM_INFINITY else soft
        assert int(actual[1])==wanted and int(actual[2])==min(wanted//2,256<<20),q.stdout
        query=[line for line in raw.splitlines() if "prlimit64(" in line]
        assert len(query)==2 and all("prlimit64(0, RLIMIT_STACK, NULL," in line and re.search(r"=\s*0$",line) for line in query),raw
        assert "setrlimit(" not in raw
        targets.append({"label":label,"soft":int(actual[1]),"budget":int(actual[2]),"actualReadOnlyQueries":len(query)})
    target("inherited",parent[0])
    if not a.installed:
        # Lower only the isolated child, with at least 1MiB actual soft
        # stack; never raise. Current environment normally has >=8MiB.
        child=2<<20 if parent[0]==resource.RLIM_INFINITY else min(2<<20,parent[0]//2)
        assert child>=1<<20 and (parent[1]==resource.RLIM_INFINITY or child<=parent[1]),parent
        target("child-lowered",child,child)
    assert resource.getrlimit(resource.RLIMIT_STACK)==parent
    result={"scope":"actual-native-query-only-stack-budget","installed":a.installed,"actions":events,
            "retainedProviderReceipt":str(a.resume_provider.resolve()) if a.resume_provider else None,
            "parentResourceUnchanged":True,"parentSoftHard":parent,"targets":targets,"consumerBytes":obj.stat().st_size,
            "providerBytes":objs[0].stat().st_size if objs else 0,"actualInputs":len(paths),"link":proof,
            "elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
