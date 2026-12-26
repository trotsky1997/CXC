#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual Native optional Core closure/identity and typed module smoke."""
import argparse,json,os,subprocess,time,tempfile
from pathlib import Path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler",type=Path,required=True)
    p.add_argument("--cx-include",type=Path,required=True)
    p.add_argument("--directory",type=Path,required=True)
    p.add_argument("--module-root",type=Path,required=True)
    a=p.parse_args();driver=a.compiler.resolve(strict=True)
    cx=a.cx_include.resolve(strict=True);evidence=a.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    installer=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
    module_root=a.module_root.absolute()
    observations={}
    def run(label,cmd,rc=0):
        start=time.monotonic_ns()
        r=subprocess.run(list(map(str,cmd)),capture_output=True,timeout=120)
        elapsed=time.monotonic_ns()-start
        (evidence/(label+".stdout")).write_bytes(r.stdout)
        (evidence/(label+".stderr")).write_bytes(r.stderr)
        observations[label]={"rc":r.returncode,"elapsed_ns":elapsed}
        assert r.returncode==rc,(label,r.returncode,r.stdout,r.stderr)
        return r.stdout
    def install(label,root,selected,extra=(),rc=0):
        cmd=["python3",installer,"--compiler",driver,"--root",root,"--target","linux-x64","--json","--component",selected,*extra]
        raw=run(label,cmd,rc)
        if rc:
            assert not root.exists()
            return None
        d=json.loads(raw);observations[label]["receipt"]=d
        assert d["accepted"] and d["coreHeaderFiles"]==25 and d["coreHeaderBytes"]>0
        assert d["discovery"]["capabilities"]["corePackagingScope"]=="native-core-package-v1"
        return d
    def inspect(label,root,selected,rc=0):
        raw=run(label,[root/"bin/cxc","sdk","inspect","--root",root,"--target","linux-x64","--json","--component",selected],rc)
        if rc:return None
        d=json.loads(raw);observations[label]["receipt"]=d
        assert d["accepted"]
        return d
    with tempfile.TemporaryDirectory(dir=evidence,prefix="core-package-") as tmp:
        d=Path(tmp);headers=d/"headers"
        install("missing-source",d/"bad","core-headers",rc=2)
        install("unexpected-source",d/"bad","core",["--cx-include",cx],rc=2)
        h=install("install-headers",headers,"core-headers",["--cx-include",cx])
        assert h["selectedComponents"]==["core","core-headers"] and h["coreModuleRecords"]==0
        inspect("headers-no-module",headers,"core-module",2)
        m=install("install-module",module_root,"core-module",["--cx-include",cx])
        assert m["selectedComponents"]==["core","core-headers","core-module"]
        assert m["coreModuleRecords"]==2 and m["coreModuleBmiBytes"]>0 and m["coreModuleObjectBytes"]>0
        discovery=m["discovery"]
        assert discovery["work"]["coreHeaderBytes"]==0
        public=discovery["components"]["core-headers"];component=discovery["components"]["core-module"]
        assert public["headerFiles"]==25 and public["headerExtentBytes"]==m["coreHeaderBytes"]
        assert component["module"]=="cx.core" and component["cxxEdition"]==23
        assert {r["name"] for r in component["exportRecords"]}=={"cx_core_byte_in_range","cx_core_capacity_in_range"}
        assert Path(component["bmi"]).stat().st_size==m["coreModuleBmiBytes"]
        assert Path(component["obj"]).stat().st_size==m["coreModuleObjectBytes"]
        # Physically missing optional module is invisible to base/header inspection.
        bmi=Path(component["bmi"]);held=bmi.with_suffix(".held")
        bmi.rename(held)
        try:
            b=inspect("base-no-module-probe",module_root,"core")
            assert b["selectedComponents"]==["core"] and b["work"]["coreHeaderFiles"]==b["work"]["coreModuleBmiBytes"]==0
            h=inspect("headers-no-module-probe",module_root,"core-headers")
            assert h["selectedComponents"]==["core","core-headers"] and h["work"]["coreHeaderFiles"]==25 and h["work"]["coreModuleBmiBytes"]==0
            inspect("selected-missing-module",module_root,"core-module",2)
        finally:held.rename(bmi)
        header=Path(public["path"])/"cx/core/strict.hpp";held_header=header.with_suffix(".held")
        header.rename(held_header)
        try:
            b=inspect("base-no-header-probe",module_root,"core")
            assert b["work"]["coreHeaderFiles"]==0
            inspect("selected-missing-header",module_root,"core-headers",2)
        finally:held_header.rename(header)
        # Actual selected source proof, not merely an inspector claim.
        sdk=[module_root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++23","--sysroot="+str(module_root/"sysroot")]
        src=d/"storage.cpp";src.write_text('#include <cx/core/strict.hpp>\nint main(){cx::ScalarBufferStorage b{1,2,3,42};return b[3];}\n')
        obj=d/"storage.obj";safety=d/"storage.jsonl"
        run("unselected-header",[*sdk,"--strict","-c",src,"-o",obj],1);assert not obj.exists()
        run("selected-header",[*sdk,"--sdk-component=core-headers","--strict","--safety-report="+str(safety),"-c",src,"-o",obj])
        summary=next(json.loads(l) for l in safety.read_text().splitlines() if json.loads(l)["kind"]=="summary")
        assert summary["accepted"] and summary["validatedABI"] and summary["arrayPhysicalRegions"]==4 and summary["sdkHeaderInputs"]>0
        observations["selected-header"]["summary"]=summary
        # Same actual module ABI names as public header, not source concatenation.
        client=d/"client.cpp";client.write_text('import cx.core;\nint main(){if(!cx_core_byte_in_range(255u)||cx_core_byte_in_range(256u))return 1;if(!cx_core_capacity_in_range(64)||cx_core_capacity_in_range(-1))return 2;return 42;}\n')
        mo=d/"client.obj";facts=d/"import.json"
        mflags=["--module-import=cx.core="+str(bmi),"--module-import-facts="+str(facts),"-c",client,"-o",mo]
        run("module-import",[*sdk,*mflags])
        assert json.loads(facts.read_text())["accepted"]
        exe=d/"module.exe";linkfacts=d/"link.json"
        run("module-link",[*sdk,"--linker=cxclinker","--link-facts",linkfacts,mo,Path(component["obj"]),"-o",exe])
        proof=json.loads(linkfacts.read_text())["proof"];assert proof["accepted"] and proof["validatedImage"]
        observations["module-link"]["proof"]=proof
        run("module-run",[exe],42)
    (evidence/"observations.json").write_text(json.dumps(observations,indent=2)+"\n")
    print("NATIVE_S34_CORE_PACKAGE_PASS",len(observations))
if __name__=="__main__":main()
