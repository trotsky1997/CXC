#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual independently installed SDK component selections and physical refusals."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--minimal-root",required=True,type=Path)
    parser.add_argument("--modular-root",required=True,type=Path)
    parser.add_argument("--directory",required=True,type=Path)
    args=parser.parse_args()
    minimal=args.minimal_root.resolve(strict=True);modular=args.modular_root.resolve(strict=True)
    evidence=args.directory.resolve();evidence.mkdir(parents=True,exist_ok=True)
    observed={}
    def invoke(label,command,expected=0,fragment=None):
        start=time.monotonic_ns()
        p=subprocess.run(list(map(str,command)),capture_output=True,timeout=120)
        observed[label]={"rc":p.returncode,"elapsed_ns":time.monotonic_ns()-start}
        (evidence/(label+".stdout")).write_bytes(p.stdout)
        (evidence/(label+".stderr")).write_bytes(p.stderr)
        assert p.returncode==expected,(label,p.returncode,p.stdout,p.stderr)
        if fragment:
            assert not p.stdout and fragment.lower() in p.stderr.decode(errors="replace").lower(),(label,p.stdout,p.stderr)
        return p
    def inspect(label,root,selected=False,error=None,target="linux-x64"):
        command=[root/"bin/cxc","sdk","inspect","--root",root,"--target",target,"--json"]
        if selected:command+=["--component","modules"]
        result=invoke(label,command,2 if error else 0,error)
        if error:return None
        proof=json.loads(result.stdout)
        assert proof["accepted"] and proof["assemblyScope"]=="native-sdk-components-v1" and proof["driverIdentity"]=="same-file",proof
        assert proof["selectedComponents"]==(["core","modules"] if selected else ["core"]),proof
        assert proof["work"]["headerFiles"]==10 and proof["work"]["archiveMembers"]==2,proof
        if not selected:
            assert "modules" not in proof["components"] and all(proof["work"][key]==0 for key in ("moduleBmiBytes","moduleObjectBytes","moduleRecords")),proof
        else:
            component=proof["components"]["modules"]
            assert component["kind"]=="native-bmi-object" and component["available"] and component["module"]=="cx.sdk" and component["cxxEdition"]==23,component
            assert component["exportedFunctions"]==proof["work"]["moduleRecords"]==2,component
            assert {r["symbol"] for r in component["exportRecords"]}=={"cx_sdk_min","cx_sdk_max"},component
            assert all(r["returnType"]=="i32" and r["parameterTypes"]==["i32","i32"] and r["linkage"]=="C" and r["attachment"]=="global-module" and r["noexcept"] for r in component["exportRecords"]),component
            assert component["bmiBytes"]==proof["work"]["moduleBmiBytes"]==Path(component["bmi"]).stat().st_size
            assert component["objectBytes"]==proof["work"]["moduleObjectBytes"]==Path(component["obj"]).stat().st_size
        observed[label]["proof"]=proof
        return proof
    p=inspect("actual-minimal-core",minimal)
    assert p["profile"]=="native-minimal" and p["installedComponents"]==["core"]
    inspect("actual-minimal-missing-modules",minimal,True,"not installed")
    p=inspect("actual-modular-default-core",modular)
    assert p["profile"]=="native-modular" and p["installedComponents"]==["core","modules"]
    actual=inspect("actual-modular-selected",modular,True)
    with tempfile.TemporaryDirectory(prefix="native-s27-component-validation-",dir=evidence) as temp:
        root=Path(temp).resolve()/"owned-sdk"
        manifest=root/"share/cxc/sdk.json"
        (root/"bin").mkdir(parents=True);manifest.parent.mkdir(parents=True)
        include=root/"sysroot/usr/include";include.mkdir(parents=True)
        modules=root/"sysroot/usr/lib/cxc/modules";modules.mkdir(parents=True)
        bmi=modules/"cx.sdk.bmi";obj=modules/"cx.sdk.obj"
        # Only the exact running CXC is hardlinked; never modify it.
        # All mutable fixture records and optional material are copies.
        os.link(modular/"bin/cxc",root/"bin/cxc")
        shutil.copyfile(modular/"share/cxc/sdk.json",manifest)
        for name in ("limits.h","stdint.h","stddef.h","string.h","climits","cstdint","cstddef","cstring","float.h","cfloat"):
            shutil.copyfile(modular/"sysroot/usr/include"/name,include/name)
        shutil.copyfile(modular/"sysroot/usr/lib/libcxrt-minimal.a",root/"sysroot/usr/lib/libcxrt-minimal.a")
        shutil.copyfile(Path(actual["components"]["modules"]["bmi"]),bmi)
        shutil.copyfile(Path(actual["components"]["modules"]["obj"]),obj)
        genuine_manifest=manifest.read_bytes();genuine_bmi=bmi.read_bytes();genuine_obj=obj.read_bytes()
        core=inspect("owned-default",root)
        inspect("owned-selected",root,True)
        bmi.unlink()
        deferred=inspect("missing-optional-default",root)
        assert deferred["work"]["pathProbes"]==core["work"]["pathProbes"],deferred
        inspect("missing-optional-selected",root,True,"module BMI is missing")
        bmi.symlink_to(Path(actual["components"]["modules"]["bmi"]))
        inspect("linked-optional-selected",root,True,"module BMI is missing")
        bmi.unlink();bmi.write_bytes(genuine_bmi)
        obj.unlink()
        inspect("missing-object-selected",root,True,"module object is missing")
        obj.mkdir()
        inspect("directory-object-selected",root,True,"module object is missing")
        obj.rmdir();obj.write_bytes(genuine_obj)
        def manifest_bad(label,mutation,fragment):
            data=json.loads(genuine_manifest);mutation(data)
            manifest.write_text(json.dumps(data))
            inspect(label,root,error=fragment)
            manifest.write_bytes(genuine_manifest)
        manifest_bad("missing-module-declaration",lambda d:d["files"].pop("sysroot/usr/lib/cxc/modules/cx.sdk.bmi"),"missing required module components")
        manifest_bad("wrong-module-kind",lambda d:d["files"]["sysroot/usr/lib/cxc/modules/cx.sdk.obj"].update(kind="native-header"),"component kind mismatch")
        manifest_bad("inconsistent-minimal-profile",lambda d:d.update(profile="native-minimal"),"unexpected module components")
        manifest_bad("wrong-target-descriptor",lambda d:d.update(triple="aarch64-pc-linux-gnu"),"triple mismatch")
        inspect("unsupported-target",root,error="target",target="linux-arm64")
        bmi.write_bytes(genuine_bmi[:7])
        inspect("malformed-BMI-unselected",root)
        inspect("malformed-BMI-selected",root,True,"BMI byte extent")
        bmi.write_bytes(genuine_bmi)
        obj.write_bytes(genuine_obj[:20])
        inspect("malformed-object-selected",root,True,"native SDK module:")
        obj.write_bytes(genuine_obj)
        # Generate an actual valid alternative Native provider (never execute
        # its material as SDK code). The wrong edition/definition is real,
        # not a fabricated assertion in its BMI or object.
        alt=Path(temp)/"alternate.cppm";alt_bmi=Path(temp)/"alternate.bmi";alt_obj=Path(temp)/"alternate.obj"
        alt.write_text('export module cx.sdk;\nexport extern "C" int cx_sdk_min(int a,int b) noexcept {return a;}\nexport extern "C" int different(int a,int b) noexcept {return b;}\n')
        invoke("actual-alternate-provider",[root/"bin/cxc","--backend=native","--target=linux","--compile-device=cpu","-std=c++26","--strict","-c",alt,
               "--module-provider=cx.sdk","--module-bmi="+str(alt_bmi),"--module-facts="+str(Path(temp)/"alt.json"),"-o",alt_obj])
        bmi.write_bytes(alt_bmi.read_bytes())
        inspect("genuine-wrong-edition-selected",root,True,"edition")
        bmi.write_bytes(genuine_bmi)
        obj.write_bytes(alt_obj.read_bytes())
        inspect("genuine-wrong-definition-selected",root,True,"unexpected or non-callable export")
        obj.write_bytes(genuine_obj)
        inspect("restored-exact-selection",root,True)
    (evidence/"observations.json").write_text(json.dumps(observed,indent=2)+"\n")
    print("NATIVE_S27_SDK_COMPONENT_VALIDATION_CLI_PASS cases="+str(len(observed)))
if __name__=="__main__":main()
