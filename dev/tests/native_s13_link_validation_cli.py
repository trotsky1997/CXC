# SPDX-License-Identifier: Apache-2.0
"""Exercise the actual Native strict compile -> separately checked linker -> run."""
import argparse
import json
import struct
import subprocess
import time
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    a=p.parse_args()
    d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
    fixture=Path(__file__).resolve().parent/"fixtures/native_s13_link_validation"
    compiler=a.compiler.resolve()
    profile=[str(compiler),"--backend=native","--target=linux","--compile-device=cpu","-std=c++23"]
    link=[*profile,"--linker=cxclinker"]
    observations={}
    def run(label,args,expected=0,diagnostic=None):
        start=time.monotonic_ns()
        r=subprocess.run(list(map(str,args)),cwd=d,capture_output=True,timeout=60)
        elapsed=time.monotonic_ns()-start
        (d/(label+".stdout")).write_bytes(r.stdout)
        (d/(label+".stderr")).write_bytes(r.stderr)
        if diagnostic:
            assert 0<r.returncode<126 and diagnostic in r.stderr.decode(),(label,r.returncode,r.stderr)
        else:
            assert r.returncode==expected,(label,r.returncode,r.stderr)
        observations[label]={"rc":r.returncode,"elapsed_ns":elapsed}
        print(f"{label} PASS rc={r.returncode} elapsed_ns={elapsed}")
    for file in ("strict-main","nontext-entry","no-entry"):
        (d/(file+".cpp")).write_bytes((fixture/(file+".cpp")).read_bytes())
        (d/(file+".o")).unlink(missing_ok=True)
    for name in ("strict-report.jsonl","good","good.json","nontext","nontext.json","missing","missing.json"):
        (d/name).unlink(missing_ok=True)
    run("strict-compile",[*profile,"--strict","--safety-report=strict-report.jsonl",
         "-c","strict-main.cpp","-o","strict-main.o"])
    events=[json.loads(line) for line in (d/"strict-report.jsonl").read_text().splitlines()]
    summary=next(event for event in events if event["kind"]=="summary")
    assert summary["accepted"] and summary["validatedABI"] and summary["validatedObject"]
    observations["strict-compile"]["actualCompileProof"]=summary
    run("checked-link",[*link,"--link-facts","good.json","strict-main.o","-o","good"])
    report=json.loads((d/"good.json").read_text())
    proof=report["proof"]
    image=(d/"good").read_bytes()
    assert struct.unpack_from("<HH",image,16)==(2,62)
    entry=struct.unpack_from("<Q",image,24)[0]
    assert proof["scope"]=="native-link-scope-v1" and proof["validatedInputs"] and proof["validatedImage"],proof
    assert proof["accepted"] and proof["entryAddress"]==entry and proof["executableBytes"]==len(image),proof
    for key in ("inputSectionsChecked","inputSymbolsChecked","inputRelocationsChecked"):
        assert proof[key]>0,proof
    observations["checked-link"]["actualLinkProof"]=proof
    run("checked-executable",[d/"good"],expected=42)
    run("nontext-object",[*profile,"-c","nontext-entry.cpp","-o","nontext-entry.o"])
    # The link receives a legitimate C++ object, but its _start is data.
    # Failure must not replace an existing output nor publish a new facts file.
    (d/"nontext").write_bytes(b"prior-output\n")
    run("nontext-rejected",[*link,"-nostdlib","--link-facts","nontext.json",
        "nontext-entry.o","-o","nontext"],diagnostic="process entry is not a text definition")
    assert (d/"nontext").read_bytes()==b"prior-output\n" and not (d/"nontext.json").exists()
    run("no-entry-object",[*profile,"-c","no-entry.cpp","-o","no-entry.o"])
    run("missing-entry-rejected",[*link,"-nostdlib","--link-facts","missing.json",
         "no-entry.o","-o","missing"],diagnostic="no process entry")
    assert not (d/"missing").exists() and not (d/"missing.json").exists()
    (d/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("S13_LINK_VALIDATION_CLI_PASS cases="+str(len(observations)))
if __name__=="__main__":
    main()
