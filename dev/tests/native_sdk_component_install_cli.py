#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual selected installation, no-replace, and independent physical consumption."""
import argparse,json,os
from pathlib import Path
import subprocess,sys,time

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",required=True,type=Path)
    p.add_argument("--directory",required=True,type=Path)
    a=p.parse_args()
    d=a.directory.resolve();d.mkdir(parents=True,exist_ok=True)
    compiler=a.compiler.resolve(strict=True)
    installer=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
    observations={}
    def run(name,cmd,rc=0,error=None):
        t=time.monotonic_ns()
        r=subprocess.run(list(map(str,cmd)),cwd=d,capture_output=True,timeout=180)
        dt=time.monotonic_ns()-t
        (d/(name+".stdout")).write_bytes(r.stdout)
        (d/(name+".stderr")).write_bytes(r.stderr)
        observations[name]={"rc":r.returncode,"elapsed_ns":dt}
        assert r.returncode==rc,(name,r.returncode,r.stdout,r.stderr)
        if error: assert error in r.stderr.decode() and not r.stdout,(name,r.stderr,r.stdout)
        if r.stdout and r.stdout.startswith(b"{"): observations[name]["report"]=json.loads(r.stdout)
        print(name,"PASS",r.returncode,dt)
        return observations[name].get("report")
    c=d/"core";m=d/"modular"
    def install(name,root,*extra,rc=0,error=None,target="linux-x64"):
        return run(name,[sys.executable,installer,"--compiler",compiler,"--root",root,"--target",target,"--json",*extra],rc,error)
    core=install("install-core",c)
    module=install("install-modular",m,"--component","modules")
    for receipt,root,selected in ((core,c,["core"]),(module,m,["core","modules"])):
        assert receipt["accepted"] and receipt["selectedComponents"]==selected
        assert receipt["assemblyScope"]=="native-sdk-components-v1"
        manifest=json.loads((root/"share/cxc/sdk.json").read_text())
        assert receipt["installedBytes"]==sum((root/path).stat().st_size for path in manifest["files"])+(root/"share/cxc/sdk.json").stat().st_size
        assert receipt["moduleBmiBytes"]==receipt["discovery"]["work"]["moduleBmiBytes"]
        assert receipt["moduleRecords"]==receipt["discovery"]["work"]["moduleRecords"]
        assert receipt["moduleObjectBytes"]==receipt["discovery"]["work"]["moduleObjectBytes"]
    assert core["moduleCompileElapsedNs"]==core["moduleBmiBytes"]==core["moduleObjectBytes"]==core["moduleRecords"]==0
    assert module["moduleCompileElapsedNs"]>0 and module["moduleRecords"]==2
    assert not (c/"sysroot/usr/lib/cxc").exists()
    assert set(x.relative_to(m).as_posix() for x in m.rglob("*") if x.is_file())==set(json.loads((m/"share/cxc/sdk.json").read_text())["files"])|{"share/cxc/sdk.json"}
    def inspect(name,root,*extra,rc=0,error=None):
        return run(name,[root/"bin/cxc","sdk","inspect","--root",root,"--target","linux-x64","--json",*extra],rc,error)
    q=inspect("modular-unselected",m)
    assert q["installedComponents"]==["core","modules"] and q["selectedComponents"]==["core"]
    assert "modules" not in q["components"] and all(q["work"][k]==0 for k in ("moduleBmiBytes","moduleObjectBytes","moduleRecords"))
    # Existing valid installation cannot be overwritten by selecting another closure.
    previous=(c/"share/cxc/sdk.json").read_bytes()
    install("existing-root",c,"--component","modules",rc=2,error="SDK root already exists")
    assert (c/"share/cxc/sdk.json").read_bytes()==previous and not (c/"sysroot/usr/lib/cxc").exists()
    for name,args,target,error in (
        ("unsupported-component",["--component","std"],"linux-x64","unsupported or duplicate Native SDK component"),
        ("duplicate-component",["--component","modules","--component","modules"],"linux-x64","unsupported or duplicate Native SDK component"),
        ("unsupported-target",[],"windows-x64","unsupported Native SDK target")):
        root=d/name
        install(name,root,*args,rc=2,error=error,target=target)
        assert not root.exists()
    (d/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("NATIVE_SDK_INSTALL_COMPONENTS_PASS",len(observations))
if __name__=="__main__": main()
