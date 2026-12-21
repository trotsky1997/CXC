#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Retain the configured GNU link inputs and the cppgm target description for self-hosting."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parents[1]
DEV = ROOT / "dev"
FILES = ("gcc/gcc.o", "gcc/ggc-none.o", "gcc/gcc-urlifier.o", "gcc/options-urls.o",
         "gcc/cp/g++spec.o", "gcc/driver-i386.o", "gcc/libcommon-target.a",
         "gcc/libcommon.a", "libcpp/libcpp.a", "libbacktrace/.libs/libbacktrace.a",
         "libiberty/libiberty.a", "libdecnumber/libdecnumber.a")


def source_ids():
    sources = []
    for name in ("libcxc", "cxclinker"):
        with (ROOT / "sdk/packages" / name / "cx.toml").open("rb") as f:
            sources.extend(tomllib.load(f)["native"]["sources"])
    if sources[:1] != ["dev/cppgm.cpp"] or not all(
            s.startswith("dev/src/") and s.endswith(".cpp") for s in sources[1:]):
        raise ValueError("unexpected CXC engine sources")
    ids = [source[len("dev/src/"):-4] for source in sources[1:]]
    if not ids or len(ids) != len(set(ids)):
        raise ValueError("incorrect native source set")
    for name in ids:
        p = Path(name + ".cpp")
        if p.is_absolute() or ".." in p.parts or not (DEV / "src" / p).is_file():
            raise ValueError(f"invalid native source {name}")
    return ids


def save(build, prefix, objcopy, host_config, target, resource):
    out = prefix / "lib/cxc-bootstrap"
    out.mkdir(parents=True, exist_ok=True)
    flags = dict(os.environ, CPPGM_BUILD_HOST_CXX=host_config, CPPGM_STDLIB_FLAGS="")
    config = subprocess.check_output(["perl", "gen_builtin_host_config.pl"], cwd=DEV, env=flags)
    if b"kHostPredefinedMacros" not in config:
        raise ValueError("missing host compiler definitions")
    header = out / "cppgm_builtin_host_config.h"
    header.write_bytes(config)
    subprocess.run([objcopy, "--redefine-sym", "main=cxc_gnu_main",
                    build / "gcc/gcc-main.o", out / "gnu_main.o"], check=True)
    names = ["gnu_main.o"]
    for rel in FILES:
        name = Path(rel).name
        shutil.copyfile(build / rel, out / name)
        names.append(name)
    if target == "windows":
        if resource is None:
            raise ValueError("missing Windows manifest resource")
        shutil.copyfile(resource, out / "manifest.o")
        names.append("manifest.o")
    ids = source_ids()
    files = {n: hashlib.sha256((out / n).read_bytes()).hexdigest() for n in names + [header.name]}
    record = {"schema": "cxc.bootstrap.inputs.v1", "target": target, "link": names,
              "sources": ids, "sha256": files}
    (out / "inputs.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    print(f"Staged {len(ids)} native translation units and {len(names)} GNU driver inputs")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--build", type=Path, required=True)
    ap.add_argument("--prefix", type=Path, required=True)
    ap.add_argument("--objcopy", default="objcopy")
    ap.add_argument("--host-config", default="g++")
    ap.add_argument("--target", choices=("linux", "windows"), default="linux")
    ap.add_argument("--resource", type=Path)
    a = ap.parse_args()
    save(a.build, a.prefix, a.objcopy, a.host_config, a.target, a.resource)
