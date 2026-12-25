#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Install GNU hosted named-module artifacts; emit a mapper and link inputs for a moved pack."""
import argparse
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile

NAME = re.compile(r"[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*(?::[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)?", re.ASCII)
IDENTITY = {"compiler", "target", "dialect", "abi"}
SCHEMA = "cxc.hosted-module-pack.v1"

def identity(value):
    if not isinstance(value,dict) or set(value)!=IDENTITY or any(
            not isinstance(x,str) or not x.strip() for x in value.values()):
        raise ValueError("compiler, target, dialect and ABI identity are required")
    return value

def compiler_identity(cxc,dialect,abi):
    exe=Path(cxc).resolve(strict=True)
    def query(*args):
        proc=subprocess.run([exe,*args],text=True,capture_output=True,timeout=30)
        value=proc.stdout.strip()
        if proc.returncode or not value:raise ValueError("CXC Hosted identity probe failed: "+str(args))
        return value
    return identity({"compiler":query("--version")+" / GNU "+query("--backend=gcc","-dumpfullversion"),
                     "target":query("--backend=gcc","-dumpmachine"),"dialect":dialect,"abi":abi})

def relative(value):
    if not isinstance(value,str) or not value or any(x in value for x in ("\\","\r","\n","\x00")):
        raise ValueError("expected a relative artifact path")
    p=PurePosixPath(value)
    if p.is_absolute() or '..' in p.parts or not p.parts or ':' in p.parts[0]:
        raise ValueError("artifact path escapes its pack")
    return Path(*p.parts)

def material(root, value):
    p=(root/relative(value)).resolve(strict=True)
    if not p.is_relative_to(root) or not p.is_file() or not p.stat().st_size:
        raise ValueError("missing or out-of-tree artifact: "+str(value))
    return p

def module_name(row):
    value=row["logical-name"]
    if not isinstance(value,str) or not NAME.fullmatch(value):
        raise ValueError("only named modules and partitions are supported")
    return value

def install(spec, destination):
    spec=Path(spec).resolve(strict=True); root=spec.parent
    data=json.loads(spec.read_text());coords=identity(data["identity"])
    units=[]; blobs=[];names=set();ids=set();used=set(); all_requires=set()
    for i,item in enumerate(data["units"]):
        key=relative(item["id"]).as_posix()
        if key in ids:raise ValueError("duplicate TU identity: "+key)
        ids.add(key)
        obj=material(root,item["object"]);report_path=material(root,item["p1689"])
        report=json.loads(report_path.read_text()); rules=report.get("rules",[])
        # The current CXC Hosted GNU -fdeps-format=p1689r5 dialect reports 0/0.
        if (report.get("version"),report.get("revision"))!=(0,0) or len(rules)!=1:raise ValueError(f"expected one actual P1689 rule per TU: version={report.get('version')} count={len(rules)} file={report_path.name}")
        rule=rules[0]
        if (root/rule['primary-output']).resolve()!=obj:raise ValueError("P1689 primary-output disagrees with object")
        provides=rule.get("provides",[]); requires=[module_name(x) for x in rule.get("requires",[])]
        if len(provides)>1 or bool(provides)!=("cmi" in item):raise ValueError("provider and CMI must correspond")
        out={"id":key,"object":f"objects/{i}.o","requires":requires}
        files=[(obj,out["object"])]
        if provides:
            name=module_name(provides[0])
            if name in names:raise ValueError("duplicate module provider: "+name)
            names.add(name);out.update(name=name,cmi=f"cmi/{i}.gcm")
            cmi=material(root,item["cmi"])
            observed=provides[0].get("compiled-module-path")
            if observed and (root/observed).resolve()!=cmi:raise ValueError("P1689 CMI differs from material")
            files.append((cmi,out["cmi"]))
        for source,target in files:
            if source in used:raise ValueError("TUs cannot share an object or CMI")
            used.add(source);blobs.append((source,target))
        units.append(out);all_requires.update(requires)
    if not units or not names or all_requires-names:raise ValueError("pack requires a complete named-module closure")
    doc={"schema":SCHEMA,"identity":coords,"units":units}
    destination=Path(destination).absolute()
    if destination.exists():raise ValueError("destination already exists")
    destination.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent,prefix=".cxc-modules-") as temp:
        stage=Path(temp)/"pack"; stage.mkdir()
        for source,target in blobs:
            to=stage/target;to.parent.mkdir(exist_ok=True);shutil.copyfile(source,to)
        (stage/"modules.json").write_text(json.dumps(doc,indent=2)+"\n",encoding="utf-8")
        stage.rename(destination)
    return doc

def consumer(pack, wanted, mapper):
    root=Path(pack).resolve(strict=True);doc=json.loads((root/"modules.json").read_text())
    if doc.get("schema")!=SCHEMA or identity(doc["identity"])!=identity(wanted):
        raise ValueError("incompatible hosted module pack identity")
    rows=[];objects=[];names=set()
    for unit in doc["units"]:
        objects.append(str(material(root,unit["object"])))
        if "name" in unit:
            name=module_name({"logical-name":unit["name"]})
            if name in names:raise ValueError("duplicate installed module name")
            names.add(name);cmi=material(root,unit["cmi"])
            if any(ch in str(cmi) for ch in "\r\n"):raise ValueError("unrepresentable mapper filename")
            rows.append(name+" "+str(cmi))
    mapper=Path(mapper)
    mapper=mapper.parent.resolve(strict=True)/mapper.name
    # The mapper is consumer-local. Never rewrite package material or replace a caller file.
    if mapper.is_relative_to(root) or any(ch in str(mapper) for ch in "?\r\n"):
        raise ValueError("expected a caller-owned mapper path outside the pack")
    with mapper.open("x",encoding="utf-8",newline="\n") as f:
        f.write("\n".join(rows)+"\n")
    base=["--backend=gcc","-std="+wanted["dialect"]]
    if wanted["dialect"]=="c++29":base.insert(0,"--experimental")
    return {"compileFlags":[*base,"-fmodules","-fmodule-mapper="+str(mapper)],
            "linkFlags":base,"linkObjects":objects}

def main():
    p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest="command",required=True)
    i=sub.add_parser("install");i.add_argument("spec",type=Path);i.add_argument("destination",type=Path)
    c=sub.add_parser("consume");c.add_argument("pack",type=Path);c.add_argument("mapper",type=Path)
    descriptor=sub.add_parser("identity")
    for command in (c,descriptor):
        command.add_argument("--cxc",type=Path,required=True)
        command.add_argument("--dialect",choices=["c++23","c++29"],required=True)
        command.add_argument("--abi",required=True)
    args=p.parse_args()
    try:
        if args.command=="install":result=install(args.spec,args.destination)
        else:
            selected=compiler_identity(args.cxc,args.dialect,args.abi)
            result=selected if args.command=="identity" else consumer(args.pack,selected,args.mapper)
        print(json.dumps(result))
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        p.exit(1,"cxc module pack: "+str(e)+"\n")
if __name__=="__main__":main()
