#!/usr/bin/env python3
"""Native S15 canonical SDK discovery command, real capability and route receipts."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

p=argparse.ArgumentParser()
p.add_argument("--compiler",required=True,type=Path)
args=p.parse_args()
compiler=args.compiler.resolve()
def invoke(argv,expect=0):
    start=time.monotonic_ns()
    r=subprocess.run([str(v) for v in argv],capture_output=True,text=True,timeout=60)
    print("actual rc",r.returncode,"elapsed_ns",time.monotonic_ns()-start,argv[1:4])
    assert r.returncode==expect,(argv,r.returncode,r.stdout,r.stderr)
    return r
def rejected(argv,fragment):
    r=invoke(argv,2)
    assert not r.stdout and fragment in r.stderr,(argv,r.stdout,r.stderr)
with tempfile.TemporaryDirectory(prefix="cxc-s15-route-") as work:
    root=Path(work)/"minimal SDK"
    (root/"bin").mkdir(parents=True);(root/"sysroot").mkdir()
    (root/"share/cxc").mkdir(parents=True)
    driver=root/"bin/cxc"
    shutil.copy2(compiler,driver)
    doc={"schema":"cxc.sdk.v1","profile":"native-minimal","version":"0.1.0",
         "host":"linux","triple":"x86_64-pc-linux-gnu","frontend":"bin/cxc","sysroot":"sysroot",
         "files":{"bin/cxc":{"kind":"native-driver"}}}
    manifest=root/"share/cxc/sdk.json"
    manifest.write_text(json.dumps(doc,separators=(",",":")),encoding="utf-8")
    command=[driver,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
    report=json.loads(invoke(command).stdout)
    assert report["schema"]=="cxc.native-sdk-discovery.v1" and report["accepted"] is True
    assert report["scope"]=="native-sdk-layout-v1" and report["driverIdentity"]=="same-file"
    assert report["manifest"]==str(manifest) and report["driver"]==str(driver) and report["sysroot"]==str(root/"sysroot")
    assert report["work"]["manifestBytes"]==manifest.stat().st_size and report["work"]["driverBytes"]==64
    assert report["work"]["pathProbes"]>0
    version=json.loads(invoke([driver,"--backend=native","--compile-device=cpu","--version","--json"]).stdout)
    assert version["sdkDiscoverySchema"]==report["schema"] and version["safetyScope"]==report["capabilities"]["strictScope"]
    assert version["linkProofScope"]==report["capabilities"]["linkProofScope"]
    cross=json.loads(invoke([driver,"--backend=native","--compile-device=cpu","--target=aarch64-linux-gnu","--version","--json"]).stdout)
    assert cross["targetSelection"]["status"]=="known" and cross["targetSelection"]["selected"]=="aarch64-linux-gnu" and "sdkDiscoverySchema" not in cross,cross
    invoke([driver,"sdk","inspect","--help"])
    rejected([driver,"sdk"],"inspect command")
    rejected([driver,"sdk","inspect","--root",root,"--target","linux-x64"],"requires explicit")
    rejected([driver,"sdk","inspect","--root",root,"--root",root,"--target","linux-x64","--json"],"duplicate SDK --root")
    rejected([*command,"--target","linux-x64"],"duplicate SDK --target")
    rejected([*command,"--json"],"duplicate SDK --json")
    rejected([*command,"--backend=gcc"],"unsupported SDK inspect option")
    rejected([driver,"sdk","inspect","--root",root,"--target","windows-x64-gnu","--json"],"unsupported Native SDK target:")
    # Actual previously established in-process compiler/Strict/link path
    # uses this discovered binary, with headers disabled; not SDK installation.
    src=root/"main.cpp";src.write_text("int answer() noexcept {return 42;} int main(){return answer();}\n")
    obj=root/"main.o";safety=root/"safety.jsonl";program=root/"app";link=root/"link.json"
    base=[driver,"--backend=native","--compile-device=cpu","-nostdinc","-nostdinc++"]
    invoke([*base,"--strict","-c",src,"-o",obj,"--safety-report="+str(safety)])
    events=[json.loads(line) for line in safety.read_text().splitlines()]
    assert events[0]["scope"]==report["capabilities"]["strictScope"] and events[-1]["accepted"]
    invoke([*base,"--linker=cxclinker",obj,"-o",program,"--link-facts",link])
    proof=json.loads(link.read_text())["proof"]
    assert proof["scope"]==report["capabilities"]["linkProofScope"] and proof["runtimeScope"]==report["capabilities"]["strictScope"]
    invoke([program],42)
    print("S15_NATIVE_SDK_QUERY_ROUTE_PASS",report["work"])
