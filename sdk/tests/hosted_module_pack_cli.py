#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Produce, move and consume actual GCM/object artifacts across independent projects."""
import argparse
import json
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
pack=Path(__file__).resolve().parents[1]/"hosted_module_pack.py"
p=argparse.ArgumentParser();p.add_argument("--compiler",type=Path,required=True)
p.add_argument("--executor",type=Path,help="Launcher for the program produced by the compiler")
p.add_argument("--cpp",type=int,choices=[23,29],required=True)
args=p.parse_args();compiler=args.compiler.resolve();dialect="c++"+str(args.cpp)
def run(cmd,cwd,ok=True):
    r=subprocess.run(cmd,cwd=cwd,text=True,capture_output=True,timeout=90)
    assert (r.returncode==0)==ok,([str(x) for x in cmd],r.stdout,r.stderr);return r
with TemporaryDirectory() as work:
    home=Path(work);install=home/"stage"
    with TemporaryDirectory(dir=home) as build:
        build=Path(build);(build/"bmi").mkdir()
        mapper=build/"producer.map";mapper.write_text("ledger:abi bmi/abi.gcm\nledger bmi/public.gcm\n")
        base=[compiler,"--backend=gcc","-std="+dialect,"-fmodules","-fmodule-mapper="+str(mapper)]
        if args.cpp==29:base.insert(1,"--experimental")
        selection=["--cxc",compiler,"--dialect",dialect,"--abi","hosted-default"]
        coords=json.loads(run([sys.executable,pack,"identity",*selection],build).stdout)
        sources={
          "part":("export module ledger:abi;\nexport struct Pair {long a;long b;};\nexport Pair seed(long n){return {n+1,2*n};}\n","bmi/abi.gcm"),
          "api":("export module ledger;\nexport import :abi;\nexport Pair scale(Pair);\n","bmi/public.gcm"),
          "impl":("module ledger;\nPair scale(Pair p){return {p.a*3,p.b-1};}\n",None)}
        units=[]
        for name,(source,cmi) in sources.items():
            src=name+".cpp";obj=name+".o";ddi=name+".ddi";(build/src).write_text(source)
            run([*base,"-MD","-MF",name+".d","-fdeps-format=p1689r5","-fdeps-file="+ddi,
                 "-fdeps-target="+obj,"-c",src,"-o",obj],build)
            print("producer rule:",(build/ddi).read_text(),flush=True)
            unit={"id":src,"object":obj,"p1689":ddi}
            if cmi:unit["cmi"]=cmi
            units.append(unit)
        index=build/"artifacts.json";index.write_text(json.dumps({"identity":coords,"units":units}))
        result=json.loads(run([sys.executable,pack,"install",index,install],build).stdout)
        assert [x.get("name") for x in result["units"]]==["ledger:abi","ledger",None],result
        assert result["units"][1]["requires"]==["ledger:abi"] and result["units"][2]["requires"]==["ledger"],result
    relocated=home/"moved SDK";install.rename(relocated)
    user=home/"independent consumer";user.mkdir()
    assert not build.exists()
    mapper=user/"consumer.map"
    wrong=list(selection);wrong[-1]="different ABI"
    run([sys.executable,pack,"consume",relocated,mapper,*wrong],user,False)
    assert not mapper.exists()
    config=json.loads(run([sys.executable,pack,"consume",relocated,mapper,*selection],user).stdout)
    assert len(config["linkObjects"])==3 and str(build) not in mapper.read_text()
    (user/"adapter.cpp").write_text("import ledger;\nPair call(long x){return scale(seed(x));}\n")
    (user/"main.cpp").write_text("import ledger;\nPair call(long);\nint main(){ auto a=call(3);auto b=call(-2);return !(a.a==12&&a.b==5&&b.a==-3&&b.b==-5);}\n")
    flags=[compiler,*config["linkFlags"]]
    for tu in ("adapter","main"):
        run([compiler,*config["compileFlags"],"-c",tu+".cpp","-o",tu+".o"],user)
    # Missing producer implementation must not accidentally link against a local SDK object.
    run([*flags,"adapter.o","main.o",*config["linkObjects"][:-1],"-o","missing"],user,False)
    run([*flags,"adapter.o","main.o",*config["linkObjects"],"-o","downstream"],user)
    run(([args.executor.resolve()] if args.executor else [])+[user/"downstream"],user)
    print(f"{dialect}: 3 producer TUs / 2 installed CMIs / 2 independent consumer objects; relocated link ABI PASS")
