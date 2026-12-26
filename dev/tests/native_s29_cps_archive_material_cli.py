#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual CXC Native archive material producer/consumer for the S29 CPS boundary."""
import argparse
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk-root",required=True,type=Path)
    parser.add_argument("--installer",required=True,type=Path,help="actual source-matching Native SDK installer")
    parser.add_argument("--directory",required=True,type=Path)
    args=parser.parse_args()
    root=args.sdk_root.resolve(strict=True)
    driver=root/"bin/cxc";sysroot=root/"sysroot"
    out=args.directory.resolve();out.mkdir(parents=True,exist_ok=True)
    spec=importlib.util.spec_from_file_location("actual_sdk_install",args.installer.resolve(strict=True))
    builder=importlib.util.module_from_spec(spec);spec.loader.exec_module(builder)
    observations={}
    with tempfile.TemporaryDirectory(prefix="native-cps-archive-",dir=out) as temporary:
        d=Path(temporary)
        base=[driver,"--backend=native","--compile-device=cpu","--target=linux","-std=c++23","--sysroot="+str(sysroot),"-O0"]
        link=[driver,"--backend=native","--compile-device=cpu","--target=linux","--linker=cxclinker","--sysroot="+str(sysroot)]
        def run(label,command,expected=0,rejection=False):
            start=time.monotonic_ns()
            result=subprocess.run(list(map(str,command)),cwd=d,capture_output=True,timeout=120)
            elapsed=time.monotonic_ns()-start
            (out/(label+".stdout")).write_bytes(result.stdout)
            (out/(label+".stderr")).write_bytes(result.stderr)
            observations[label]={"rc":result.returncode,"elapsed_ns":elapsed,"argv":list(map(str,command))}
            if rejection:
                assert 0<result.returncode<126,(label,result.returncode,result.stdout,result.stderr)
            else:
                assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
            print(label,"PASS",result.returncode,elapsed,flush=True)
            return result
        for name,source in (
            ("value",'extern "C" int cx_material_min(int left,int right) noexcept { if(left<right)return left; return right; }\n'),
            ("unused",'extern "C" int cx_material_unused() noexcept { return 73; }\n')):
            cpp=d/(name+".cpp");cpp.write_text(source)
            obj=d/(name+".obj");safety=d/(name+".jsonl")
            run(name+"-actual-provider",[*base,"--strict","--safety-report="+str(safety),"-c",cpp,"-o",obj])
            raw=obj.read_bytes()
            assert raw[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",raw,16)==(1,62)
            summary=next(json.loads(line) for line in safety.read_text().splitlines() if json.loads(line).get("kind")=="summary")
            assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"]
            observations[name+"-actual-provider"]["actualSafety"]=summary
            observations[name+"-actual-provider"]["objectBytes"]=len(raw)
        prefix=d/"prefix";(prefix/"lib").mkdir(parents=True);(prefix/"include").mkdir()
        archive=prefix/"lib/libcxmaterial.a"
        start=time.monotonic_ns()
        image=builder.archive_bytes([(name+".obj",(d/(name+".obj")).read_bytes()) for name in ("value","unused")])
        archive.write_bytes(image)
        elapsed=time.monotonic_ns()-start
        assert image.startswith(b"!<arch>\n")
        observations["actualArchive"]={"bytes":len(image),"elapsed_ns":elapsed,
            "members":2,"physicalObjectBytes":sum((d/(n+".obj")).stat().st_size for n in ("value","unused"))}
        header=prefix/"include/cx_material.hpp"
        header.write_text('extern "C" int cx_material_min(int,int) noexcept;\n')
        source=d/"consumer.cpp"
        source.write_text('#include <cx_material.hpp>\nint main(){if(cx_material_min(42,71)!=42)return 1;return cx_material_min(59,42);}\n')
        obj=d/"consumer.obj";deps=d/"consumer.json"
        run("actual-ordinary-consumer",[*base,"-I"+str(header.parent),"--dependency-facts="+str(deps),"-c",source,"-o",obj])
        dependency=json.loads(deps.read_text())
        assert dependency["accepted"] and dependency["safety"]=="ordinary-native"
        assert any(row["path"]==str(header) and row["bytes"]==header.stat().st_size for row in dependency["inputs"])
        observations["actual-ordinary-consumer"]["actualDependencies"]=dependency
        # No trust transfer from the provider's separate Strict receipt:
        # unknown external call bodies are not Strict-admitted.
        old=obj.read_bytes()
        strict_report=d/"external-strict.jsonl"
        run("unknown-external-body-strict-refused",[*base,"-I"+str(header.parent),"--strict","--safety-report="+str(strict_report),"-c",source,"-o",obj],rejection=True)
        assert obj.read_bytes()==old
        if strict_report.exists():
            summary=next(json.loads(line) for line in strict_report.read_text().splitlines() if json.loads(line).get("kind")=="summary")
            assert not summary["accepted"]
            observations["unknown-external-body-strict-refused"]["actualSafety"]=summary
        exe=d/"consumer";facts=d/"link.json"
        run("actual-native-archive-link",[*link,"--stats","--link-facts",facts,obj,archive,"-o",exe])
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"]
        assert proof["linker"]=="cxclinker" and proof["sdkRoot"]==str(root)
        assert proof["archiveInputs"]==2
        assert proof["archiveMembersDecoded"]-proof["sdkRuntimeMembersDecoded"]==2
        assert proof["archiveMembersSelected"]-proof["sdkRuntimeMembersSelected"]==1
        assert proof["executableBytes"]==exe.stat().st_size
        observations["actual-native-archive-link"]["actualLink"]=proof
        run("actual-execute",[exe],expected=42)
        # Fail closed when actual external archive is unavailable. Never run
        # a failed program or replace the retained good output.
        earlier=exe.read_bytes();retained_facts=facts.read_bytes()
        bad=d/"absent.a"
        run("missing-archive-refused",[*link,"--link-facts",facts,obj,bad,"-o",exe],rejection=True)
        assert not bad.exists() and exe.read_bytes()==earlier and facts.read_bytes()==retained_facts
    (out/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("S29_NATIVE_CPS_ARCHIVE_MATERIAL_CLI_PASS",len(observations))
if __name__=="__main__":
    main()
