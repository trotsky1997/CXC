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


def payload_recipe():
    """Only source-defined information belongs in the reproducible SDK tree.

    This names the mandatory profile and the checked-in target recipe. Actual
    producer identities and complete effective commands belong in the external
    receipt, not here. source.json itself pins all frontend/support inputs.
    """
    return dict(schema="cxc.cpp2.recipe.v1", sourceSha256=sha(SOURCE / "source.json"),
                recipeSha256=sha(ROOT / "sdk/packages/cpp2/cx.toml"), flags=list(PROFILE))


def pin(path):
    path = Path(path).resolve(strict=True)
    check(path.is_file(), "missing Cpp2 build input " + str(path))
    return dict(path=str(path), sha256=sha(path))


def validate_receipt(receipt, product):
    """Check live tools, source, object and output before installing a product.

    A receipt is evidence from the successful build orchestration, not a user
    trust flag. Its hashes are captured before/after compilation by the caller;
    this check prevents accidentally sealing a different tool/object/product.
    """
    check(receipt.get("schema") == "cxc.cpp2.build-receipt.v1"
          and receipt.get("recipe") == payload_recipe(), "Cpp2 receipt source/recipe mismatch")
    tools = receipt.get("tools", {})
    check(isinstance(tools, dict) and set(tools) in ({"compiler", "frontend"},
          {"cx", "compiler", "frontend"}), "missing Cpp2 producer evidence")
    for name, item in {**tools, **{n: receipt[n] for n in ("source", "object", "product")}}.items():
        check(isinstance(item, dict) and pin(item["path"]) == item,
              "changed Cpp2 build evidence " + name)
    check(Path(receipt["product"]["path"]).samefile(product), "Cpp2 receipt names another product")
    check(receipt["source"]["sha256"] == sources()["files"]["source/cppfront.cpp"],
          "Cpp2 receipt source does not match the frontend")
    compile_args, link = receipt["commands"]["compile"], receipt["commands"]["link"]
    compiler = Path(tools["compiler"]["path"])
    if "cx" in tools:
        invocation = receipt["commands"].get("invocation", [])
        check(invocation and Path(invocation[0]).samefile(tools["cx"]["path"]),
              "Cpp2 receipt names another CX producer")
    check(compile_args and link and Path(compile_args[0]).samefile(compiler)
          and Path(link[0]).samefile(compiler) and all(f in compile_args for f in PROFILE)
          and [f for f in compile_args if f.startswith("-std=")] == [PROFILE[0]]
          and "-O2" in compile_args and "-c" in compile_args,
          "Cpp2 receipt has the wrong compiler/profile")
    output = Path(receipt["object"]["path"])
    check("-o" in compile_args and Path(compile_args[compile_args.index("-o") + 1]).samefile(output)
          and any(Path(a).is_absolute() and Path(a).is_file() and Path(a).samefile(output)
                  for a in link[1:]), "Cpp2 receipt does not link the recorded target object")
    directory = Path(receipt["directory"])
    source = Path(receipt["source"]["path"])
    check(any((directory / a).is_file() and (directory / a).samefile(source)
              for a in compile_args[1:] if not a.startswith("-")),
          "Cpp2 receipt does not compile the recorded source")
    check("-o" in link, "Cpp2 receipt has no link output")
    destination = Path(link[link.index("-o") + 1])
    if not destination.is_absolute():
        destination = directory / destination
    check(destination == Path(receipt["product"]["path"])
          or destination == Path(receipt["product"]["path"] + ".pending"),
          "Cpp2 receipt has another link output")
    return receipt


def workspace_receipt(report, cx, compiler, workspace, cx_sha256, command):
    """Bind the Cpp2 target in an actual successful CX workspace build report."""
    workspace = Path(workspace).resolve(strict=True)
    compiler, cx = Path(compiler).resolve(strict=True), Path(cx).resolve(strict=True)
    cc = report["compiler"]
    unit, = [u for u in report["units"] if u["package"] == "cxc-cpp2"]
    product = Path(report["outputs"]["cxc-cpp2"]).resolve(strict=True)
    obj = Path(unit["object"]).resolve(strict=True)
    source = Path(unit["source"]).resolve(strict=True)
    check(not unit["cached"] and not unit["syntaxOnly"] and cc["family"] == "cxc"
          and cc["engine"] == "gcc" and sha(compiler) == cc["driverSha256"]
          and sha(cx) == cx_sha256 and source == workspace / "sdk/frontends/cpp2/source/cppfront.cpp"
          and sha(source) == unit["sourceSha256"]
          and obj.is_relative_to(workspace) and product.is_relative_to(workspace),
          "Cpp2 workspace evidence does not match the successful target")
    suffix = ".exe" if compiler.suffix == ".exe" else ""
    frontend = compiler.parent.parent / "libexec/gcc" / cc["triple"] / cc["engineVersion"] / ("cc1plus" + suffix)
    check(sha(frontend) == cc["frontendSha256"], "Cpp2 hosted frontend changed")
    receipt = dict(schema="cxc.cpp2.build-receipt.v1", mode="cx-workspace", recipe=payload_recipe(),
                   tools=dict(cx=pin(cx), compiler=pin(compiler), frontend=pin(frontend)),
                   commands=dict(invocation=list(map(str, command)), compile=unit["arguments"],
                                 link=report["links"]["cxc-cpp2"]), directory=unit["directory"],
                   source=pin(source), object=pin(obj), product=pin(product))
    return validate_receipt(receipt, product)


def install(prefix, product, host, receipt):
    doc = sources()
    validate_receipt(receipt, product)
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
                    files=files, sourceSha256=sha(SOURCE / "source.json"), build=payload_recipe())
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
        check(doc.get("build") == payload_recipe(), "Cpp2 payload has a noncanonical build recipe")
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
    if report:
        report = report.resolve()
        check(not report.is_relative_to(prefix) and not report.exists() and not report.is_symlink(),
              "choose a new Cpp2 receipt outside the SDK")
    build_dir = Path(tempfile.mkdtemp(prefix=prefix.name + "-cpp2-build-", dir=prefix.parent))
    report = report or build_dir / "receipt.json"
    report.parent.mkdir(parents=True, exist_ok=True)
    product = build_dir / ("cppfront.exe" if host == "windows" else "cppfront")
    obj = build_dir / "cppfront.o"
    compile_args = [compiler, *profile, "-c", "sdk/frontends/cpp2/source/cppfront.cpp", "-o", obj]
    link_args = [compiler, *profile, obj, *link, "-o", product]
    run(compile_args)
    run(link_args)
    check(all(sha(Path(p)) == digest for p, digest in pins.items()) and sources() == doc,
          "Cpp2 build inputs changed")
    proof = dict(schema="cxc.cpp2.build-receipt.v1", mode="stage-zero", recipe=payload_recipe(),
                 tools=dict(compiler=pin(compiler), frontend=pin(cc1)),
                 commands=dict(compile=list(map(str, compile_args)), link=list(map(str, link_args))),
                 directory=str(ROOT), source=pin(SOURCE / "source/cppfront.cpp"),
                 object=pin(obj), product=pin(product))
    validate_receipt(proof, product)
    # Receipts are intentionally outside the SDK payload. Keep successful
    # compilation evidence even if subsequent installation fails.
    with report.open("x", encoding="utf-8", newline="\n") as output:
        json.dump(dict(schema="cxc.cpp2.stage-zero.v1", receipt=proof), output, sort_keys=True, indent=2)
        output.write("\n")
    installed = install(prefix, product, host, proof)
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
