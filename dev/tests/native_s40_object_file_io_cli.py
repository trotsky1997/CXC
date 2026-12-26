#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual shared file/assembly-byte prerequisites and affected real production assembly writer."""
import argparse,json,os,re,subprocess,tempfile,time
from pathlib import Path
BINARY=bytes((0,1,127,128,255,42))
LISTING=b'\t.ascii "A'+b'\\"'+b'\\\\'+b'\\000\\177\\200\\377\\012'+b'"\n\t.inst 0xaf\n\t.reloc BASE+7, name,-9223372036854775808\n\t.size 18446744073709551615\n'
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--strace",default="strace")
    p.add_argument("--production",action="store_true",help="Only affected real compiler assembly output; no duplicate direct user target")
    p.add_argument("--production-compare-prior",type=Path,help="One affected AssemblyWriter file action against genuine previous production receipt; no repeat stdout/missing-dir controls")
    a=p.parse_args();driver=a.compiler.resolve(strict=True);sdk=driver.parent.parent
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=False)
    repo=Path(__file__).resolve().parents[2];fixture=Path(__file__).resolve().parent/"fixtures/native_object_file_io"
    env={**os.environ,"LC_ALL":"C","NO_COLOR":"1"};start=time.monotonic();actions=[]
    assert not (a.production and a.production_compare_prior)
    result={"scope":"affected-actual-production-assembly-hash-owner" if a.production_compare_prior else
            ("affected-actual-production-assembly" if a.production else "direct-scoped-ordinary-native-file-io"),
            "fullNativeStrictSelfBootstrapAccepted":False,"actions":actions}
    with tempfile.TemporaryDirectory(prefix="native-object-io-",dir=evidence) as tmp:
        root=Path(tmp).resolve()
        def run(label,argv,kind,trace_set="execve"):
            trace=evidence/(label+".trace");t=time.monotonic()
            q=subprocess.run([a.strace,"-f","-e","trace="+trace_set,"-s","8192","-o",str(trace),*map(str,argv)],
                cwd=root,env=env,capture_output=True,timeout=180,umask=0o077)
            for suffix,raw in ((".stdout",q.stdout),(".stderr",q.stderr),(".exit",str(q.returncode).encode())):
                (evidence/(label+suffix)).write_bytes(raw)
            actual=trace.read_text();actions.append({"step":label,"kind":kind,"rc":q.returncode,"elapsedSeconds":time.monotonic()-t})
            assert re.findall(r'execve\("([^"]+)"',actual)==[str(argv[0])],(label,actual)
            return q,actual
        def finish(status,blocked=None):
            result["status"]=status
            if blocked:result["blockedAt"]=blocked
            result["observedWork"]={k:sum(x["kind"]==k for x in actions) for k in ("inspect","compile","link","target")}
            result["elapsedSeconds"]=time.monotonic()-start
            (evidence/"observation.json").write_text(json.dumps(result,indent=2));print(json.dumps(result))
            return 0 if status=="accepted" else 2
        flags=[driver,"--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(sdk/"sysroot"),
            "--sdk-component=freestanding-runtime","-ffreestanding","-fno-exceptions","-nostdinc","-nostdinc++","-O0"]
        if a.production_compare_prior:
            prior=a.production_compare_prior.resolve(strict=True)
            previous=json.loads((prior/"observation.json").read_text())
            assert previous["scope"]=="affected-actual-production-assembly" and previous["status"]=="accepted"
            assert previous["fileStdoutEqual"] and previous["priorUnchanged"]
            assert [(x["step"],x["rc"]) for x in previous["actions"]]==[
                ("assembly-file",0),("assembly-stdout",0),("assembly-missing-dir",1)]
            prior_file=prior/"actual.s";before=prior_file.read_bytes()
            assert before==(prior/"assembly-stdout.stdout").read_bytes()
            assert len(before)==previous["physicalAssemblyBytes"] and before
            source=fixture/"production.cpp";listing=root/"actual.s"
            assert str(source) in (prior/"assembly-file.trace").read_text()
            q,trace=run("assembly-affected-file",[*flags,"-S",source,"-o",listing],"compile","execve,connect")
            assert "connect(" not in trace
            if q.returncode:
                return finish("blocked",{"phase":"assembly-affected-file","rc":q.returncode,
                    "stderr":q.stderr.decode(errors="replace")})
            physical=listing.read_bytes();(evidence/"actual.s").write_bytes(physical)
            result["physicalAssemblyBytes"]=len(physical)
            result["priorAssemblyBytes"]=len(before)
            result["priorListing"]=str(prior_file)
            result["priorUnchanged"]=prior_file.read_bytes()==before
            result["fileMatchesPriorActual"]=physical==before
            if physical!=before or not result["priorUnchanged"]:
                return finish("blocked",{"phase":"physical-prior-listing-comparison"})
            return finish("accepted")
        if a.production:
            source=fixture/"production.cpp";listing=root/"actual.s"
            q,_=run("assembly-file",[*flags,"-S",source,"-o",listing],"compile")
            if q.returncode:return finish("blocked",{"phase":"assembly-file","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
            physical=listing.read_bytes();assert physical and b".section" in physical and b".note.GNU-stack" in physical
            (evidence/"actual.s").write_bytes(physical)
            q,_=run("assembly-stdout",[*flags,"-S",source,"-o","-"],"compile")
            assert q.returncode==0 and q.stdout==physical,(q.returncode,q.stderr)
            q,_=run("assembly-missing-dir",[*flags,"-S",source,"-o",root/"absent"/"file.s"],"compile")
            assert q.returncode!=0 and not (root/"absent"/"file.s").exists() and listing.read_bytes()==physical
            result["physicalAssemblyBytes"]=len(physical);result["fileStdoutEqual"]=True;result["priorUnchanged"]=True
            return finish("accepted")
        q,_=run("inspect",[driver,"sdk","inspect","--root",sdk,"--target","linux-x64","--json","--component","freestanding-runtime"],"inspect")
        assert q.returncode==0 and json.loads(q.stdout)["accepted"]
        src=fixture/"main.cpp";obj=root/"file-io.obj";diag=evidence/"diagnostic.json";dep=evidence/"dependencies.json"
        q,_=run("compile",[*flags,"--diagnostic-facts="+str(diag),"--dependency-facts="+str(dep),"-c",src,"-o",obj],"compile")
        if q.returncode:
            assert not obj.exists()
            return finish("blocked",{"phase":"compile","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        actual=json.loads(dep.read_text());assert actual["accepted"] and actual["objectBytes"]==obj.stat().st_size
        paths={Path(row["path"]).resolve(strict=True) for row in actual["inputs"]}
        source_paths={src,repo/"dev/src/support/byte_output.h",repo/"dev/src/support/file_bytes.h",repo/"dev/src/support/quoted_byte_runs.h"}
        assert source_paths<=paths and all(path in source_paths or path.is_relative_to(sdk) for path in paths),paths
        result["objectBytes"]=obj.stat().st_size;result["actualInputCount"]=len(paths)
        app=root/"file-io.app";facts=evidence/"link.json"
        q,_=run("link",[driver,"--backend=native","--target=linux","--compile-device=cpu","--sysroot="+str(sdk/"sysroot"),
            "--sdk-component=freestanding-runtime","-ffreestanding","--linker=cxclinker","--link-facts",facts,obj,"-o",app],"link")
        if q.returncode:return finish("blocked",{"phase":"link","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedImage"] and proof["executableBytes"]==app.stat().st_size
        assert proof["sdkOutputMembersSelected"]==1
        result["link"]=proof
        q,trace=run("target",[app],"target","execve,openat,close,read,write,lseek,mmap,munmap")
        if q.returncode!=42:return finish("blocked",{"phase":"target","rc":q.returncode,"stderr":q.stderr.decode(errors="replace")})
        assert q.stdout==q.stderr==b"" and (root/"bytes.bin").read_bytes()==BINARY and (root/"empty.bin").read_bytes()==b""
        assert (root/"listing.s").read_bytes()==LISTING and not (root/"invalid.bin").exists() and not (root/"absent-dir").exists()
        for name in ("bytes.bin","empty.bin","listing.s"):(evidence/name).write_bytes((root/name).read_bytes())
        rows={k:[ln for ln in trace.splitlines() if re.search(r"\b"+k+r"\(",ln)] for k in ("openat","close","read","write","lseek","mmap","munmap")}
        assert any('"missing.bin"' in row and "ENOENT" in row for row in rows["openat"])
        assert any('"absent-dir/out"' in row and "ENOENT" in row for row in rows["openat"])
        assert not any('"invalid.bin"' in row for row in rows["openat"])
        assert rows["lseek"] and rows["write"] and rows["read"]
        result["actualSyscalls"]=rows
        result["actualOutput"]={"binaryBytes":len(BINARY),"assemblyBytes":len(LISTING),"emptyBytes":0,"ambientBytes":0}
        return finish("accepted")
if __name__=="__main__":raise SystemExit(main())
