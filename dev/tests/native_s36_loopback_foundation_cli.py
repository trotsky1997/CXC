#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected bounded loopback readiness/transport; no external peers."""
import argparse,json,subprocess,time,tempfile
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--network-root",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    root=a.network_root.absolute()
    installer=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
    samples=Path(__file__).resolve().parent/"fixtures/native_loopback_foundation"
    observed={}
    def run(label,cmd,rc=0,cwd=None):
        start=time.monotonic_ns()
        r=subprocess.run(list(map(str,cmd)),capture_output=True,cwd=cwd,timeout=120)
        (evidence/(label+".stdout")).write_bytes(r.stdout);(evidence/(label+".stderr")).write_bytes(r.stderr)
        observed[label]={"rc":r.returncode,"elapsed_ns":time.monotonic_ns()-start}
        assert r.returncode==rc,(label,r.returncode,r.stdout,r.stderr)
        return r.stdout
    install=json.loads(run("install",["python3",installer,"--compiler",driver,"--root",root,"--target","linux-x64","--component","network","--json"]))
    assert install["selectedComponents"]==["core","network"] and install["networkArchiveMembers"]==1
    assert install["networkObjectBytes"]>0 and install["networkCompileElapsedNs"]>0
    observed["install"]["receipt"]=install
    component=install["discovery"]["components"]["network"];archive=Path(component["archive"])
    assert component["archiveBytes"]==archive.stat().st_size
    sdk=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot")]
    base=[*sdk,"--sdk-component=network"]
    inspect=[root/"bin/cxc","sdk","inspect","--root",root,"--target","linux-x64","--json"]
    held=archive.with_suffix(".held");archive.rename(held)
    try:
        q=json.loads(run("unselected-missing",inspect))
        assert q["selectedComponents"]==["core"] and q["work"]["networkHeaderFiles"]==q["work"]["networkArchiveBytes"]==0
        run("selected-missing",[*inspect,"--component","network"],2)
    finally:held.rename(archive)
    run("independent-system",[*inspect,"--component","system"],2)
    with tempfile.TemporaryDirectory(dir=evidence,prefix="loopback-") as work:
        d=Path(work);obj=d/"loopback.obj";exe=d/"loopback";facts=d/"loopback.link.json"
        run("compile",[*base,"-c",samples/"loopback.cpp","-o",obj])
        observed["compile"]["objectBytes"]=obj.stat().st_size
        run("link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",exe])
        proof=json.loads(facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedImage"] and proof["sdkNetworkArchive"]==str(archive)
        assert proof["sdkNetworkMembersDecoded"]==proof["sdkNetworkMembersSelected"]==1
        observed["link"]["proof"]=proof
        run("actual-loopback",[exe],42,d)
        capacity_obj=d/"capacity.obj";capacity_exe=d/"capacity";capacity_facts=d/"capacity.link.json"
        run("capacity-compile",[*base,"-c",samples/"capacity.cpp","-o",capacity_obj])
        run("capacity-link",[*base,"--linker=cxclinker","--link-facts",capacity_facts,capacity_obj,"-o",capacity_exe])
        proof=json.loads(capacity_facts.read_text())["proof"]
        assert proof["accepted"] and proof["validatedImage"] and proof["sdkNetworkMembersSelected"]==1
        observed["capacity-link"]["proof"]=proof
        observed["capacity-compile"]["objectBytes"]=capacity_obj.stat().st_size
        run("capacity-run",[capacity_exe],42,d)
        obj=d/"reject.obj"
        run("unselected-header",[*sdk,"-c",samples/"strict.cpp","-o",obj],1);assert not obj.exists()
        safety=d/"strict.jsonl"
        run("strict-unknown",[*base,"--strict","--safety-report="+str(safety),"-c",samples/"strict.cpp","-o",obj],1)
        assert not obj.exists()
        rows=[json.loads(l) for l in safety.read_text().splitlines()]
        assert not any(r.get("accepted") for r in rows) and any(r.get("code")=="CXN0001" for r in rows)
        observed["strict-unknown"]["safety"]=rows
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S36_LOOPBACK_FOUNDATION_PASS",len(observed))
if __name__=="__main__":main()
