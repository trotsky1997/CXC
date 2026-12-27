#!/usr/bin/env python3
"""Canonical SDK query route on the current physically installed Native profile."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time
p=argparse.ArgumentParser()
p.add_argument("--sdk",required=True,type=Path)
args=p.parse_args();root=args.sdk.resolve(strict=True)
driver=root/"bin/cxc"
manifest=root/"share/cxc/sdk.json"
def invoke(argv,expect=0):
    start=time.monotonic_ns()
    r=subprocess.run([str(v) for v in argv],capture_output=True,text=True,timeout=60)
    print("actual rc",r.returncode,"elapsed_ns",time.monotonic_ns()-start,argv[1:4])
    assert r.returncode==expect,(argv,r.returncode,r.stdout,r.stderr)
    return r
def rejected(argv,fragment):
    r=invoke(argv,2)
    assert not r.stdout and fragment in r.stderr,(argv,r.stdout,r.stderr)
command=[driver,"sdk","inspect","--root",root,"--target","linux-x64","--json"]
report=json.loads(invoke(command).stdout)
assert report["schema"]=="cxc.native-sdk-discovery.v1" and report["accepted"]
assert report["scope"]=="native-sdk-layout-v1" and report["driverIdentity"]=="same-file"
assert report["manifest"]==str(manifest) and report["driver"]==str(driver)
assert report["work"]["manifestBytes"]==manifest.stat().st_size and report["work"]["driverBytes"]==64
assert report["work"]["headerFiles"]==10 and report["work"]["archiveMembers"]==2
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
with tempfile.TemporaryDirectory(prefix="cxc-s16-route-") as work:
    out=Path(work);src=out/"main.cpp"
    src.write_text("#include <stdint.h>\nint32_t answer() noexcept {return 42;} int main(){return answer();}\n")
    obj=out/"main.o";safety=out/"safety.jsonl";program=out/"app";link=out/"link.json";dep=out/"dep.d"
    base=[driver,"--backend=native","--compile-device=cpu","-nostdinc","-nostdinc++","--sysroot="+report["sysroot"]]
    invoke([*base,"--strict","-MD","-MF",dep,"-c",src,"-o",obj,"--safety-report="+str(safety)])
    events=[json.loads(line) for line in safety.read_text().splitlines()]
    assert events[0]["scope"]==report["capabilities"]["strictScope"] and events[-1]["accepted"]
    assert events[-1]["sdkHeaderInputs"]>0 and str(root/"sysroot/usr/include/stdint.h") in dep.read_text()
    invoke([*base,"--linker=cxclinker",obj,"-o",program,"--link-facts",link])
    proof=json.loads(link.read_text())["proof"]
    assert proof["scope"]==report["capabilities"]["linkProofScope"] and proof["runtimeScope"]==report["capabilities"]["strictScope"]
    assert proof["sdkScope"]=="native-sdk-installed-v1" and proof["sdkRuntimeMembersDecoded"]==2 and proof["sdkRuntimeMembersSelected"]==0
    invoke([program],42)
    print("S16_NATIVE_SDK_QUERY_ROUTE_PASS",report["work"])
