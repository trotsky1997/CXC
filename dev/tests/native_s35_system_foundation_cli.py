#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected native local foundation; only authored benign local child."""
import argparse,json,os,subprocess,time,tempfile
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--system-root",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True)
    evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    root=a.system_root.absolute()
    installer=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
    samples=Path(__file__).resolve().parent/"fixtures/native_system_foundation"
    observed={}
    def run(label,cmd,rc=0,cwd=None,env=None):
        start=time.monotonic_ns()
        r=subprocess.run(list(map(str,cmd)),capture_output=True,cwd=cwd,env=env,timeout=120)
        (evidence/(label+".stdout")).write_bytes(r.stdout);(evidence/(label+".stderr")).write_bytes(r.stderr)
        observed[label]={"rc":r.returncode,"elapsed_ns":time.monotonic_ns()-start}
        assert r.returncode==rc,(label,r.returncode,r.stdout,r.stderr)
        return r.stdout
    install=json.loads(run("install",["python3",installer,"--compiler",driver,"--root",root,"--target","linux-x64","--component","system","--json"]))
    assert install["selectedComponents"]==["core","system"] and install["systemArchiveMembers"]==1
    observed["install"]["receipt"]=install
    selected=install["discovery"]["components"]["system"]
    archive=Path(selected["archive"])
    assert archive.is_file() and selected["archiveBytes"]==archive.stat().st_size
    assert install["systemObjectBytes"]>0 and install["systemCompileElapsedNs"]>0
    sdk=[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(root/"sysroot")]
    base=[*sdk,"--sdk-component=system"]
    inspect=[root/"bin/cxc","sdk","inspect","--root",root,"--target","linux-x64","--json"]
    held=archive.with_suffix(".held");archive.rename(held)
    try:
        q=json.loads(run("unselected-missing",inspect))
        assert q["selectedComponents"]==["core"] and q["work"]["systemHeaderFiles"]==q["work"]["systemArchiveBytes"]==0
        run("selected-missing",[*inspect,"--component","system"],2)
    finally:held.rename(archive)
    with tempfile.TemporaryDirectory(dir=evidence,prefix="system-") as work:
        d=Path(work);(d/"linked").symlink_to("result")
        for name in ("child","parent"):
            src=samples/(name+".cpp");obj=d/(name+".obj");exe=d/name;facts=d/(name+".link.json")
            run(name+"-compile",[*base,"-c",src,"-o",obj])
            run(name+"-link",[*base,"--linker=cxclinker","--link-facts",facts,obj,"-o",exe])
            proof=json.loads(facts.read_text())["proof"]
            assert proof["accepted"] and proof["validatedImage"] and proof["sdkSystemArchive"]==str(archive)
            assert proof["sdkSystemMembersDecoded"]==proof["sdkSystemMembersSelected"]==1
            observed[name+"-link"]["proof"]=proof
            observed[name+"-compile"]["objectBytes"]=obj.stat().st_size
        run("actual-parent",[d/"parent"],42,d,dict(os.environ,PARENT_ONLY="not inherited"))
        assert not (d/"temporary").exists() and not (d/"result").exists() and (d/"linked").is_symlink()
        obj=d/"reject.obj"
        run("unselected-header",[*sdk,"-c",samples/"strict.cpp","-o",obj],1);assert not obj.exists()
        safety=d/"strict.jsonl"
        run("strict-unknown",[*base,"--strict","--safety-report="+str(safety),"-c",samples/"strict.cpp","-o",obj],1)
        assert not obj.exists()
        rows=[json.loads(l) for l in safety.read_text().splitlines()]
        assert not any(r.get("accepted") for r in rows) and any(r.get("code")=="CXN0001" for r in rows)
        observed["strict-unknown"]["safety"]=rows
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S35_SYSTEM_FOUNDATION_PASS",len(observed))
if __name__=="__main__":main()
