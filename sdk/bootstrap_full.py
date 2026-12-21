#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Rebuild the entire Linux CXC toolchain twice, including the hosted passes and runtime."""

import argparse
import hashlib
import json
import os
import shutil
from pathlib import Path
import subprocess
import sys
import runpy
import time

HERE = Path(__file__).resolve().parent
TARGET = "x86_64-pc-linux-gnu"
REL = f"{TARGET}/17.0.0"
PREFIX = "stage/opt/cxc"


RUNTIME = runpy.run_path(str(Path(__file__).resolve().parent / "runtime_sources.py"))

def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream,"sha256").hexdigest()


def inventory(sdk):
    bins = ["bin/" + n for n in ["cxc","cxc-native","gcc","g++","cpp","gcov"]]
    passes = [f"libexec/gcc/{REL}/" + n for n in ["cc1","cc1plus","collect2","lto1","lto-wrapper"]]
    support = [f"lib/gcc/{REL}/" + n
               for n in ["libgcc.a","libgcc_eh.a",*("lib" + n + ".a" for n in RUNTIME["NAMES"]),"crtbegin.o","crtend.o"]]
    libs = ["lib64/" + n for n in ["libstdc++.a","libstdc++.so.6","libgcc_s.so.1","libatomic.a",
                                    "libgomp.a","libasan.a","libubsan.a","libtsan.a"]]
    public = Path(__file__).resolve().parent / "runtime/include/cx"
    headers = ["include/c++/17.0.0/cx/" + p.name for p in sorted(public.iterdir())
               if p.is_file() and p.suffix in (".hpp", ".cppm")]
    headers += ["include/c++/17.0.0/cxlib/" + n for n in RUNTIME["OVERLAYS"]]
    return {name:digest(sdk/name) for name in bins + passes + support + libs + headers}


def environment(sdk,jobs):
    env = dict(os.environ)
    for key in ("CX_CXX","CX_CXC","CPATH","CPLUS_INCLUDE_PATH","C_INCLUDE_PATH","GCC_EXEC_PREFIX",
                "LIBRARY_PATH","COMPILER_PATH","MAKEFLAGS","MAKELEVEL","DEPENDENCIES_OUTPUT",
                "GCC_COLORS","CFLAGS","CXXFLAGS","LDFLAGS","CPPFLAGS","LD_PRELOAD"):
        env.pop(key,None)
    env.update(PATH=str(sdk/"bin")+os.pathsep+env["PATH"], LD_LIBRARY_PATH=str(sdk/"lib64"),
               CC=str(sdk/"bin/gcc"),CXX=str(sdk/"bin/cxc"),JOBS=str(jobs),
               TZ="UTC",LC_ALL="C",SOURCE_DATE_EPOCH="1797120000",PYTHONDONTWRITEBYTECODE="1")
    return env


def check_seed(sdk,jobs):
    info = json.loads(subprocess.check_output([sdk/"bin/cxc","--version","--json"],env=environment(sdk,jobs)))
    if info["schema"] != "cxc.driver.v1" or info["backend"] != "gcc" or not info["inProcess"]:
        raise ValueError("a hosted CXC seed is required")
    if not Path(info["executable"]).samefile(sdk/"bin/cxc"):
        raise ValueError("driver resolved outside the selected prefix")
    return digest(sdk/"bin/cxc")


def preserve_interrupted(current, host):
    """Keep the GNU build while separating all previously staged inputs."""
    # A failed attempt after staging starts can leave the private producer
    # bound to replacement link objects and the SDK only partly installed.
    if current.is_symlink() or host.is_symlink():
        raise ValueError("unexpected link in the private bootstrap tree")
    if not (current / "engine").exists():
        return
    items = (current / "engine", current / "stage", host)
    for item in items:
        if item.is_symlink() or (item.exists() and
                                 (not item.is_dir() or item.resolve() != item)):
            raise ValueError("unexpected bootstrap tree " + str(item))
    interrupted = current / ("interrupted-" + str(time.time_ns()))
    interrupted.mkdir()
    for item in items:
        if item.exists():
            item.rename(interrupted / item.name)


def build(args,n,previous):
    destination = args.work/f"generation-{n}"
    current = args.work/"linux"
    producer = check_seed(previous,args.jobs)
    # genchecksum hashes the textual linker command, including CXX. Use the
    # same real prefix each time and keep its exact bytes for later replay.
    host = args.work / "producer"
    if args.resume:
        preserve_interrupted(current, host)
    if not host.exists():
        shutil.copytree(previous, host, symlinks=True)
    if check_seed(host,args.jobs) != producer or digest(host/"bin/gcc") != digest(previous/"bin/gcc"):
        raise ValueError("the private producer does not match the previous generation")
    env = environment(host,args.jobs)
    env["CXC_BUILD_CX"] = str(args.cx)
    start = time.monotonic()
    log = args.work/f"generation-{n}.log"
    command = ["bash",HERE/"build-linux.sh",args.work,args.archive]
    print("compiling generation",n,"with",previous/"bin/cxc","log",log,flush=True)
    with log.open("ab") as output:
        subprocess.run(command,cwd=HERE.parent,check=True,env=env,
                       stdout=output,stderr=subprocess.STDOUT)
    # GCC stores its configure command in the compiler. Reuse the same source and
    # build path for both clean builds. Never share objects across the generations.
    marker = (current/"build/.cxc-host").read_text()
    if producer not in marker or str(host/"bin/cxc") not in marker:
        raise RuntimeError("the requested producer did not build the hosted compiler")
    host.rename(current / "producer")
    current.rename(destination)
    return describe(args,n,previous,time.monotonic()-start)


def describe(args,n,previous,elapsed=None):
    dest = args.work/f"generation-{n}"
    sdk = dest/PREFIX
    product = check_seed(sdk,args.jobs)
    producer = check_seed(previous,args.jobs)
    proof = dest/"build/.cxc-host"
    if producer not in proof.read_text() or str(args.work/"producer/bin/cxc") not in proof.read_text():
        raise ValueError("host record differs from previous compiler")
    artifacts = inventory(sdk)
    if product != artifacts["bin/cxc"]:
        raise ValueError("inconsistent CXC product")
    src = digest(sdk/"share/cxc/gcc-source.json")
    if src != digest(args.work/"gcc/.cxc-source.json"):
        raise ValueError("GCC source identity differs from this bootstrap")
    build_info = json.loads((dest/"engine/generation.json").read_bytes())
    if build_info["producer"] != producer or build_info["cx"] != digest(args.cx):
        raise ValueError("wrong compiler or CX build driver in full bootstrap")
    if build_info["products"]["cxc"] != product or build_info["products"]["cxc-native"] != artifacts["bin/cxc-native"]:
        raise ValueError("installed driver differs from the CX workspace product")
    return {"generation":n,"producer":producer, "producerC":digest(previous/"bin/gcc"),
            "cx":build_info["cx"], "compiled":build_info["compiled"], "flags":build_info["flags"],
            "objects":hashlib.sha256(json.dumps(build_info["objects"],sort_keys=True).encode()).hexdigest(),
            "artifacts":artifacts,"hostRecord":digest(proof),"source":src,
            "seconds":None if elapsed is None else round(elapsed,3)}


def main(args):
    args.work.mkdir(exist_ok=True,parents=True)
    args.work = args.work.resolve(strict=True)
    args.archive = args.archive.resolve()
    previous = args.sdk.resolve(strict=True)
    args.cx = args.cx.resolve(strict=True)
    if (args.work==Path("/") or (args.work/"linux") in previous.parents or
            args.work==HERE.parent or args.work.is_relative_to(HERE.parent)):
        raise ValueError("choose an isolated work root outside the checkout and seed")
    if not args.resume and any((args.work/d).exists() for d in ("linux","producer","generation-1","generation-2")):
        raise ValueError("choose an empty build root or use --resume")
    report = {"schema":"cxc.full-bootstrap.v1","host":sys.platform,"identical":False,"generations":[],
              "external":["assembler","linker","system C library and headers","GNU build utilities",
                          "GMP, MPFR, MPC, zlib and zstd development libraries"]}
    path = args.work/"bootstrap-full.json"

    def save():
        tmp = path.with_suffix(".json.partial")
        tmp.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n",encoding="utf-8")
        tmp.replace(path)

    for n in (1,2):
        tree = args.work/f"generation-{n}"
        if tree.exists():
            entry = describe(args,n,previous)
        else:
            entry = build(args,n,previous)
        report["generations"].append(entry)
        save()
        previous = tree/PREFIX
    first,second = report["generations"]
    if second["producer"] != first["artifacts"]["bin/cxc"] or second["producerC"] != first["artifacts"]["bin/gcc"]:
        raise ValueError("second generation did not use the rebuilt compiler")
    report["differences"] = [k for k,v in first["artifacts"].items() if second["artifacts"][k]!=v]
    if first["objects"] != second["objects"]:
        report["differences"].append("workspace objects")
    report["identical"] = not report["differences"]
    save()
    if args.test:
        tests = args.work/"tests-full.json"
        subprocess.run([sys.executable,"-I",HERE/"tests/run.py","--cxc",previous/"bin/cxc",
                        "--opt=-O2","--jobs",str(args.jobs),"--json",tests],check=True,
                       cwd=HERE.parent,env=environment(previous,args.jobs))
        report["tests"]=digest(tests)
        save()
    print(path,flush=True)
    if not report["identical"]:
        sys.exit("generation differences: "+", ".join(report["differences"]))
    print("Two generations match for",len(first["artifacts"]),"compiler and runtime files")


if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--sdk",type=Path,required=True)
    ap.add_argument("--cx",type=Path,required=True,help="CX executable for compiler and runtime sources")
    ap.add_argument("--work",type=Path,required=True)
    ap.add_argument("--archive",type=Path,required=True)
    ap.add_argument("-j","--jobs",type=int,default=4)
    ap.add_argument("--resume",action="store_true",help="continue in an existing bootstrap work root")
    ap.add_argument("--test",action="store_true")
    options=ap.parse_args()
    if not sys.platform.startswith("linux") or os.uname().machine!="x86_64":
        ap.error("this full bootstrap needs x86-64 Linux")
    if not 1<=options.jobs<=256:
        ap.error("expected 1..256 jobs")
    main(options)
