#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual borrowed stdout/editor artifact route and matching production alias/failure gate."""
import argparse,json,os,re,subprocess,time
from pathlib import Path
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True);p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace");p.add_argument("--production",action="store_true")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent;repo=Path(__file__).resolve().parents[2]
    out=a.directory.resolve();out.mkdir(parents=True,exist_ok=False);events=[];start=time.monotonic()
    def step(label,args,expected,trace_set="execve"):
        trace=out/(label+".trace");t=time.monotonic()
        q=subprocess.run([a.strace,"-f","-qq","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,args)],
            cwd=out,env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"},capture_output=True,timeout=180)
        events.append({"label":label,"argv":list(map(str,args)),"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
        (out/(label+".stdout")).write_bytes(q.stdout);(out/(label+".stderr")).write_bytes(q.stderr)
        (out/"events.json").write_text(json.dumps(events,indent=2))
        raw=trace.read_text();assert re.findall(r'execve\("([^"]+)"',raw)==[str(args[0])] and q.returncode==expected,(label,q.returncode,q.stderr)
        return raw,q
    if a.production:
        # Genuine maintenance driver executing the actual front-end/serializer
        # and route; not a claim that this driver itself is Native self-hosted.
        source=out/"facts.cpp";header=out/"input.hpp";bad=out/"bad.cpp";report=out/"facts.json";alias=out/"same-input.cpp"
        source.write_text('#include "input.hpp"\nint main(){return answer();}\n')
        header.write_text('inline int answer(){return 42;}\n')
        bad.write_text('int main( {\n');os.link(source,alias)
        originals={x:x.read_bytes() for x in (source,header,alias)}
        args=[driver,"--backend=native","--compile-device=cpu","-std=c++29","--emit-editor-facts","-I"+str(out)]
        _,q=step("stdout",[*args,source],0);expected=q.stdout
        facts=json.loads(expected);assert facts["format"]=="cxc.editor-facts.v1" and facts["observations"] and facts["types"]
        report.write_bytes(b"prior")
        _,q=step("file",[*args,source,"-o",report],0)
        assert not q.stdout and report.read_bytes()==expected
        _,q=step("malformed",[*args,bad,"-o",report],1)
        assert report.read_bytes()==expected
        for label,path in (("source-alias",source),("hardlink-alias",alias),("header-alias",header)):
            _,q=step(label,[*args,source,"-o",path],1)
            assert b"semantic output aliases" in q.stderr
            assert all(x.read_bytes()==v for x,v in originals.items())
        assert not list(out.glob(".cxc-output-*"))
        result={"scope":"actual-maintenance-editor-artifact-routing","actions":events,"stdoutFileBytesEqual":len(expected),
                "parseFailurePreservedPrior":True,"threeActualAliasRefusals":True,"ownedStageRemaining":0,"elapsedSeconds":time.monotonic()-start}
    else:
        src=repo/"dev/tests/fixtures/native_editor_artifact_route/main.cpp"
        flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23",f"--sysroot={sdk/'sysroot'}",
               "--sdk-component=freestanding-runtime","-ffreestanding","-O0","-nostdinc","-nostdinc++","-I",repo/"dev/src"]
        obj=out/"route.obj";deps=out/"dependencies.json"
        step("compile",[*flags,"--dependency-facts="+str(deps),"-c",src,"-o",obj],0)
        d=json.loads(deps.read_text());paths={Path(i["path"]).resolve() for i in d["inputs"]}
        assert d["accepted"] and d["complete"] and d["objectBytes"]==obj.stat().st_size
        assert {src,repo/"dev/src/driver/editor_facts_output.h",repo/"dev/src/driver/native_output_transaction.h",
                sdk/"sysroot/usr/lib/cxc/freestanding-output/include/cx/native_output_api.hpp"}<=paths
        assert not any(x.name=="fstream" for x in paths)
        app=out/"route.app";facts=out/"link.json"
        step("link",[*flags,obj,"--linker=cxclinker","--link-facts",facts,"-o",app],0)
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedImage"] and proof["sdkOutputMembersSelected"]==1 and proof["sdkPlatformMembersSelected"]==1
        (out/"facts.bin").write_bytes(b"OLD")
        raw,q=step("target",[app],42,"execve,write,openat,close,renameat,mkdirat,unlinkat,mmap,munmap")
        payload=b"A\0\xff\nB"
        assert q.stdout==b"empty\n"+payload+b"alive\n" and not q.stderr
        assert (out/"facts.bin").read_bytes()==payload and (out/"semantic.bin").read_bytes()==b"semantic\n"
        assert not list(out.glob(".cxc-output-*")) and not (out/"-").exists()
        assert not re.search(r"\bclose\(1\)",raw)
        renames=[line for line in raw.splitlines() if "renameat(" in line]
        assert len(renames)==2 and all(re.search(r"=\s*0$",line) for line in renames)
        result={"scope":"actual-native-editor-artifact-route","actions":events,"actualInputs":len(paths),"inputBytes":d["inputBytes"],
                "objectBytes":obj.stat().st_size,"fileBytes":len(payload)+9,"stdoutBytes":len(q.stdout),
                "actualWrites":sum("write(" in x for x in raw.splitlines()),"actualOpens":sum("openat(" in x for x in raw.splitlines()),
                "actualCloses":sum("close(" in x for x in raw.splitlines()),"actualRenames":len(renames),
                "actualMappings":sum("mmap(" in x for x in raw.splitlines()),"actualUnmaps":sum("munmap(" in x for x in raw.splitlines()),
                "abandonAndStickyFailurePreservedPrior":True,"stdoutStillUsable":True,"ownedStageRemaining":0,
                "link":proof,"elapsedSeconds":time.monotonic()-start}
    (out/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result));return 0
if __name__=="__main__":raise SystemExit(main())
