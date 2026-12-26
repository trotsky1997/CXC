#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual opt-in CXC TU dependency observations and transactional refusal."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--sdk-root",type=Path)
    p.add_argument("--directory",type=Path,required=True)
    args=p.parse_args()
    compiler=args.compiler.resolve()
    evidence=args.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    rows={}
    with tempfile.TemporaryDirectory(prefix="s26-tu-facts-",dir=evidence) as temp:
        r=Path(temp).resolve();source=r/"main.cpp";header=r/"shared.hpp";alias=r/"alias.hpp"
        object_=r/"main.o";facts=r/"main.json";exe=r/"app"
        header.write_text("#pragma once\nconstexpr int base=40;\n")
        os.link(header,alias)
        source.write_text('#include "shared.hpp"\n#include "alias.hpp"\n#if __has_include("optional.hpp")\n#include "optional.hpp"\n#else\nconstexpr int extra=2;\n#endif\nint main(){return base+extra;}\n')
        common=[str(compiler),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
        if args.sdk_root:common+=["--sysroot="+str(args.sdk_root.resolve()/"sysroot")]
        else:common+=["-nostdinc","-nostdinc++"]
        def run(label,argv,expected):
            start=time.monotonic_ns();q=subprocess.run(argv,capture_output=True)
            rows[label]={"rc":q.returncode,"elapsed_ns":time.monotonic_ns()-start}
            (evidence/(label+".stdout")).write_bytes(q.stdout)
            (evidence/(label+".stderr")).write_bytes(q.stderr)
            assert q.returncode==expected,(label,q.returncode,q.stderr)
        def compile_(label):
            run(label,common+["-c",str(source),"-o",str(object_),"--dependency-facts="+str(facts)],0)
            d=json.loads(facts.read_text())
            rows[label]["facts"]=d
            assert d["schema"]=="cxc.native-tu-dependencies.v1" and d["scope"]=="native-tu-dependencies-v1"
            assert d["source"]==str(source) and d["object"]==str(object_) and d["objectBytes"]==object_.stat().st_size
            assert d["accepted"] and d["safety"]=="ordinary-native" and d["complete"] and d["cacheable"]
            return d
        def observed(d):
            return {x["path"]:x for x in d["inputs"]},{x["path"]:x["opened"] for x in d["includeProbes"]}
        first=compile_("missing-optional")
        inp,probes=observed(first)
        assert inp[str(header)]["bytes"]==header.stat().st_size and inp[str(alias)]["sha256"]==inp[str(header)]["sha256"]
        assert inp[str(alias)]["inode"]==inp[str(header)]["inode"] and inp[str(source)]["bytes"]==source.stat().st_size
        assert first["inputIdentities"]==2 and first["inputBytes"]==source.stat().st_size+header.stat().st_size
        assert probes[str(r/"optional.hpp")] is False and probes[str(header)] and probes[str(alias)]
        (r/"optional.hpp").write_text("constexpr int extra=2;\n")
        second=compile_("new-optional")
        observed2,probes2=observed(second)
        assert probes2[str(r/"optional.hpp")] and str(r/"optional.hpp") in observed2
        # Edit same length and restore the actual previous timestamp. Compare
        # compiler-produced identities, not a manually calculated hash.
        old=header.stat();header.write_text(header.read_text().replace("40","41"))
        os.utime(header,ns=(old.st_atime_ns,old.st_mtime_ns))
        third=compile_("same-size-time-change")
        changed,_=observed(third)
        assert changed[str(header)]["sha256"]!=observed2[str(header)]["sha256"]
        assert changed[str(header)]["bytes"]==observed2[str(header)]["bytes"] and changed[str(alias)]["sha256"]==changed[str(header)]["sha256"]
        run("internal-link",common+["--linker=cxclinker",str(object_),"-o",str(exe)],0)
        run("real-exit43",[str(exe)],43)
        original=source.read_bytes();oldobj=object_.read_bytes();oldfacts=facts.read_bytes()
        source.write_text("int main(){return undeclared_name;}\n")
        run("compile-refusal",common+["-c",str(source),"-o",str(object_),"--dependency-facts="+str(facts)],1)
        assert object_.read_bytes()==oldobj and facts.read_bytes()==oldfacts
        source.write_text('#define JOIN(a,b) a##b\nint main(){return JOIN(__TI,ME__)[0] ? 42 : 1;}\n')
        run("actual-time-macro",common+["-c",str(source),"-o",str(object_),"--dependency-facts="+str(facts)],0)
        volatile=json.loads(facts.read_text());rows["actual-time-macro"]["facts"]=volatile
        assert volatile["volatileTime"] and not volatile["cacheable"] and volatile["complete"]
        source.write_text('#if __has_embed("unavailable.bin")\nint main(){return 1;}\n#else\nint main(){return 42;}\n#endif\n')
        cxx26=[("-std=c++26" if x=="-std=c++23" else x) for x in common]
        run("actual-resource-probe",cxx26+["-c",str(source),"-o",str(object_),"--dependency-facts="+str(facts)],0)
        resource=json.loads(facts.read_text());rows["actual-resource-probe"]["facts"]=resource
        assert resource["resourceEmbed"] and not resource["cacheable"] and not resource["complete"]
        source.write_bytes(original)
    (evidence/"observations.json").write_text(json.dumps(rows,indent=2)+"\n")
    print("CX_S26_NATIVE_TU_DEPENDENCY_FACTS_CLI_PASS 8")

if __name__=="__main__":main()
