#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Describe a CXC prefix without running a potentially foreign executable."""
import hashlib
import json
from pathlib import Path
import re
import sys
import runpy


RUNTIME = runpy.run_path(str(Path(__file__).resolve().parent / "runtime_sources.py"))
CPP2 = runpy.run_path(str(Path(__file__).resolve().parent / "cpp2_component.py"))

def sha(p):
    with p.open("rb") as src:
        return hashlib.file_digest(src,"sha256").hexdigest()


def describe(prefix):
    config = prefix / "share/cxc"
    src = Path(__file__).resolve().parents[1] / "dev/cxc.cpp"
    version = re.search(r'const char kVersion\[\] = "([0-9.]+)";', src.read_text(encoding="utf-8"))
    if not version:
        raise ValueError("missing driver version")
    lock = prefix / "lib/cxc-bootstrap/inputs.json"
    host = json.loads(lock.read_bytes())["target"]
    windows = host == "windows"
    suffix = ".exe" if windows else ""
    triple = "x86_64-w64-mingw32" if windows else "x86_64-pc-linux-gnu"
    frontend = "libexec/gcc/" + triple + "/17.0.0/cc1plus" + suffix
    components = ["bin/cxc"+suffix,"bin/cxc-native"+suffix,frontend,
                  "share/cxc/gcc-source.json","lib/cxc-bootstrap/inputs.json"]
    # A full rebuild may still use an older, separately isolated producer.
    if (prefix / "share/cxc/library.json").is_file():
        components.append("share/cxc/library.json")
    components += [f"lib/gcc/{triple}/17.0.0/lib{name}.a" for name in RUNTIME["NAMES"]]
    public = Path(__file__).resolve().parent / "runtime/include/cx"
    components += ["include/c++/17.0.0/cx/" + p.name for p in sorted(public.iterdir())
                   if p.is_file() and p.suffix in (".hpp", ".cppm")]
    components += ["include/c++/17.0.0/cxlib/" + n for n in RUNTIME["OVERLAYS"]]
    components += list(CPP2["verify"](prefix, current=True))
    doc = {"schema":"cxc.sdk.v1","version":version.group(1),"host":host,"triple":triple,
           "frontend":frontend, "files":{name:sha(prefix / name) for name in components}}
    # Break potential hard links to the seed when recording a generation.
    path = config / "sdk.json"
    tmp = path.with_suffix(".json.tmp")
    tmp.write_text(json.dumps(doc,sort_keys=True,indent=2)+"\n",encoding="utf-8",newline="\n")
    tmp.replace(path)
    print(host, "CXC", doc["version"], doc["files"][frontend])


if __name__=="__main__":
    describe(Path(sys.argv[1]).resolve(strict=True))
