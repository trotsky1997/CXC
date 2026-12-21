#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build and seal CXC's built-in Cpp2-to-standard-C++ frontend, offline.

The initial C++ seed never needs a previously installed Cpp2 translator. Each
new SDK builds this ordinary C++ target and inventories it with the driver.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "sdk/frontends/cpp2"
MANIFEST = "share/cxc/cpp2.json"
INCLUDE = "include/cxc/cpp2"
LICENSE = "share/cxc/licenses/cppfront-LICENSE"
HEADERS = ("cpp2ad_stack.h", "cpp2regex.h", "cpp2regex.h2", "cpp2taylor.h",
           "cpp2taylor.h2", "cpp2util.h")
PROFILE = ["-std=c++29", "-fmodules", "-freflection", "-fcontracts",
           "-fcontract-evaluation-semantic=enforce", "-fpattern-matching"]


def sha(path):
    with Path(path).open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def check(ok, message):
    if not ok:
        raise ValueError(message)


def version():
    match = re.search(r'const char kVersion\[\] = "([0-9.]+)";',
                      (ROOT / "dev/cxc.cpp").read_text(encoding="utf-8"))
    check(match, "missing CXC version")
    return match.group(1)


def path_in(root, name, exists=True):
    path = PurePosixPath(name)
    check(isinstance(name, str) and name and "\\" not in name and not path.is_absolute()
          and path.as_posix() == name and all(p not in (".", "..") for p in path.parts),
          "invalid Cpp2 component path " + str(name))
    result = root.joinpath(*path.parts)
    check(not any(p.is_symlink() for p in (result, *result.parents) if p != root.parent)
          and result.resolve().is_relative_to(root.resolve()), "linked Cpp2 component path " + name)
    check(not exists or result.is_file(), "missing Cpp2 component file " + name)
    return result


def sources():
    meta = SOURCE / "source.json"
    check(meta.is_file() and not meta.is_symlink(), "missing built-in Cpp2 source manifest")
    doc = json.loads(meta.read_bytes())
    files = doc.get("files")
    check(doc.get("schema") == "cxc.cpp2.source.v1" and doc.get("language") == "cx.cpp2/1"
          and re.fullmatch("[0-9a-f]{40}", doc.get("revision", "")) and isinstance(files, dict)
          and {"LICENSE", "source/cppfront.cpp", *("include/" + h for h in HEADERS)} <= files.keys(),
          "invalid built-in Cpp2 source manifest")
    actual = {p.relative_to(SOURCE).as_posix() for p in SOURCE.rglob("*") if p.is_file()}
    check(actual == {*files, "source.json"}, "unlisted or missing built-in Cpp2 source")
    for name, digest in files.items():
        check(re.fullmatch("[0-9a-f]{64}", digest) and sha(path_in(SOURCE, name)) == digest,
              "changed built-in Cpp2 source " + name)
    return doc


def executable(host):
    check(host in ("linux", "windows"), "unsupported CXC host for Cpp2")
    return "libexec/cxc/cppfront" + (".exe" if host == "windows" else "")


def install(prefix, product, host, build):
    doc = sources()
    prefix = prefix.resolve(strict=True)
    names = {executable(host): Path(product), LICENSE: SOURCE / "LICENSE",
             **{INCLUDE + "/" + name: SOURCE / "include" / name for name in HEADERS}}
    check(all(p.is_file() and not p.is_symlink() for p in names.values()),
          "invalid built-in Cpp2 product")
    files = {}
    for name, original in names.items():
        target = path_in(prefix, name, False)
        target.parent.mkdir(parents=True, exist_ok=True)
        temporary = target.with_name(target.name + ".new")
        check(not temporary.exists() and not temporary.is_symlink(), "old Cpp2 installation temporary")
        shutil.copyfile(original, temporary)
        if name == executable(host):
            temporary.chmod(0o755)
        temporary.replace(target)
        files[name] = sha(target)
    manifest = dict(schema="cxc.cpp2.v1", version=version(), language=doc["language"],
                    revision=doc["revision"], executable=executable(host), include=INCLUDE,
                    files=files, sourceSha256=sha(SOURCE / "source.json"), build=build)
    target = path_in(prefix, MANIFEST, False)
    target.parent.mkdir(parents=True, exist_ok=True)
    temporary = target.with_suffix(".json.tmp")
    check(not temporary.exists() and not temporary.is_symlink(), "old Cpp2 manifest temporary")
    temporary.write_text(json.dumps(manifest, sort_keys=True, indent=2) + "\n", encoding="utf-8", newline="\n")
    temporary.replace(target)
    verify(prefix, current=True)
    return manifest


def verify(prefix, current=False):
    prefix = prefix.resolve(strict=True)
    doc = json.loads(path_in(prefix, MANIFEST).read_bytes())
    exe = doc.get("executable")
    host = "windows" if exe == executable("windows") else "linux"
    required = {executable(host), LICENSE, *(INCLUDE + "/" + h for h in HEADERS)}
    files = doc.get("files")
    check(doc.get("schema") == "cxc.cpp2.v1" and doc.get("language") == "cx.cpp2/1"
          and re.fullmatch("[0-9a-f]{40}", doc.get("revision", "")) and exe == executable(host)
          and doc.get("include") == INCLUDE and isinstance(files, dict) and set(files) == required
          and re.fullmatch("[0-9a-f]{64}", doc.get("sourceSha256", "")), "invalid built-in Cpp2 manifest")
    for name, digest in files.items():
        check(isinstance(digest, str) and re.fullmatch("[0-9a-f]{64}", digest)
              and sha(path_in(prefix, name)) == digest, "changed built-in Cpp2 input " + name)
    if current:
        expected = sources()
        check(doc.get("version") == version() and doc["revision"] == expected["revision"]
              and doc["sourceSha256"] == sha(SOURCE / "source.json"), "Cpp2 does not match this CXC source")
        for name in HEADERS:
            check(files[INCLUDE + "/" + name] == expected["files"]["include/" + name],
                  "Cpp2 support header does not match source " + name)
        check(files[LICENSE] == expected["files"]["LICENSE"], "Cpp2 license does not match source")
    return {**files, MANIFEST: sha(prefix / MANIFEST)}


def build(prefix, compiler, host, report=None):
    doc = sources()
    compiler = compiler.resolve(strict=True)
    env = dict(os.environ)
    for name in ("CPATH", "CPLUS_INCLUDE_PATH", "C_INCLUDE_PATH", "LIBRARY_PATH", "GCC_EXEC_PREFIX",
                 "COMPILER_PATH", "DEPENDENCIES_OUTPUT", "LD_PRELOAD"):
        env.pop(name, None)
    env.update(LC_ALL="C", LANG="C", TZ="UTC", SOURCE_DATE_EPOCH="1797120000")
    env["PATH"] = str(compiler.parent) + os.pathsep + env.get("PATH", "")
    def run(args):
        r = subprocess.run([str(a) for a in args], cwd=ROOT, env=env, capture_output=True, timeout=1200)
        check(r.returncode == 0, "built-in Cpp2 build failed: " + (r.stdout + r.stderr)[-8000:].decode(errors="replace"))
        return r.stdout.decode().strip()
    triple = run([compiler, "-dumpmachine"])
    check((host == "windows" and triple == "x86_64-w64-mingw32")
          or (host == "linux" and triple == "x86_64-pc-linux-gnu"), "Cpp2 compiler target mismatch")
    cc1 = Path(run([compiler, "-print-prog-name=cc1plus"])).resolve(strict=True)
    pins = {str(p): sha(p) for p in (compiler, cc1)}
    profile = [*PROFILE, "-O2", "-g0", "-fno-strict-aliasing",
               "-ffile-prefix-map=" + str(ROOT) + "=/usr/src/cxc"]
    link = ["-static", "-Wl,--stack,16777216,--no-insert-timestamp"] if host == "windows" else ["-static-libstdc++", "-static-libgcc"]
    prefix = prefix.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="cxc-cpp2-build-", dir=prefix.parent) as td:
        product = Path(td) / ("cppfront.exe" if host == "windows" else "cppfront")
        command = [compiler, *profile, "sdk/frontends/cpp2/source/cppfront.cpp", *link, "-o", product]
        run(command)
        check(all(sha(Path(p)) == digest for p, digest in pins.items()) and sources() == doc,
              "Cpp2 build inputs changed")
        proof = dict(recipe="cxc.cpp2.build.v1", recipeSha256=sha(Path(__file__)),
                     compilerSha256=pins[str(compiler)], frontendSha256=pins[str(cc1)],
                     triple=triple, flags=profile + link)
        installed = install(prefix, product, host, proof)
    if report:
        report.write_text(json.dumps(installed, sort_keys=True, indent=2) + "\n", encoding="utf-8")
    print("Built CXC built-in Cpp2 frontend", installed["revision"], flush=True)
    return installed


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="action", required=True)
    p = sub.add_parser("build")
    p.add_argument("--prefix", type=Path, required=True)
    p.add_argument("--compiler", type=Path, required=True)
    p.add_argument("--host", choices=("linux", "windows"), required=True)
    p.add_argument("--json", type=Path)
    p = sub.add_parser("verify")
    p.add_argument("--prefix", type=Path, required=True)
    p.add_argument("--current", action="store_true")
    opt = ap.parse_args()
    if opt.action == "build":
        build(opt.prefix, opt.compiler, opt.host, opt.json)
    else:
        print(json.dumps(verify(opt.prefix, opt.current), sort_keys=True))


if __name__ == "__main__":
    main()
