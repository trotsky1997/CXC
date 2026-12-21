#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build the Linux-hosted Windows CXC driver twice through a native CX workspace."""
import argparse
import json
from pathlib import Path
import runpy
import shutil
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
TRIPLE = "x86_64-w64-mingw32"
host = runpy.run_path(str(HERE / "bootstrap.py"))
check, sha, run = (host[k] for k in ("check", "sha", "run"))


def cross_inputs(paths):
    """Reject mixed host sources, GNU driver objects and target passes."""
    runpy.run_path(str(HERE / "prepare.py"))["verify_sources"](paths / "gcc")
    win = paths / "windows"
    gnu = win / "cross-build"
    fields = {}
    for line in (gnu / "gcc/Makefile").read_text().splitlines():
        k, _, v = line.partition("=")
        fields.setdefault(k.strip(), v.strip())
    check(fields.get("target") == TRIPLE and fields.get("host") == "x86_64-pc-linux-gnu"
          and Path(fields["abs_srcdir"]).samefile(paths / "gcc/gcc")
          and Path(fields["prefix"]).samefile(win / "runtime"), "mismatched cross build")
    names = runpy.run_path(str(HERE / "driver_inputs.py"))["FILES"]
    inputs = {n: sha(gnu / n) for n in ("gcc/gcc-main.o", *names)}
    for p in ("cc1", "cc1plus", "lto1", "collect2", "lto-wrapper"):
        value = sha(gnu / "gcc" / p)
        actual = win / "runtime/libexec/gcc" / TRIPLE / "17.0.0" / p
        check(value == sha(actual), "stale cross compiler pass " + p)
        inputs["gcc/" + p] = value
    inputs["gcc-source"] = sha(paths / "gcc/.cxc-source.json")
    inputs["mingw"] = sha(HERE / "windows-sources.json")
    check((win / "tools/inputs.sha256").read_text().strip() == inputs["mingw"],
          "unmatched Windows sysroot sources")
    return inputs


def build(cx, sdk, paths, work, output):
    pinned = cross_inputs(paths)
    gnu = paths / "windows/cross-build"
    # Use a private host compiler with only its driver link inputs replaced.
    # Its C++ pass, native target, ABI and standard headers remain Linux ones.
    original = host["hosted_inputs"](sdk)
    check(pinned["gcc-source"] == original["gccSourceSha256"], "different hosted source trees")
    producer = work / "producer"
    shutil.copytree(sdk, producer, symlinks=True, ignore=shutil.ignore_patterns("cxc-bootstrap"))
    compiler = producer / "bin/cxc"
    runpy.run_path(str(HERE / "driver_inputs.py"))["save"](
        gnu, producer, "objcopy", "g++", "linux", None)
    runpy.run_path(str(HERE / "describe_sdk.py"))["describe"](producer)
    inputs = host["validate_inputs"](producer)
    selected = host["hosted_inputs"](producer)
    check(selected == dict(original, driverInputsSha256=selected["driverInputsSha256"]),
          "host changed while preparing the cross driver")
    check(selected != original and sha(compiler) == sha(sdk / "bin/cxc"), "expected cross link inputs")
    env = host["runtime_env"](compiler, work)
    env["CX_CXC"] = str(compiler)
    for key in ("CX_CXX", "CX_COMPILER", "CX_CXC_BACKEND", "CX_ARTIFACT_ROOT"):
        env.pop(key, None)

    def trial(number):
        tree = work / str(number)
        (tree / "dev").mkdir(parents=True)
        (tree / "sdk/mingw").mkdir(parents=True)
        (tree / "cx.toml").write_text('[workspace]\ndefault = "cxc"\n'
                                      '[workspace.members]\ncxc = "sdk/mingw"\n'
                                      '[policy]\nallowed-cpp = [29]\n', encoding="utf-8")
        files = ["dev/cxc.cpp", "dev/cxc_platform.h", "sdk/mingw/cx.toml"]
        for name in files:
            shutil.copyfile(ROOT / name, tree / name)
        command = [cx, "build", "--workspace", "--compiler", "cxc", "--release", "--offline",
                   "--rebuild", "--json", "-j", "1"]
        report = json.loads(run(command, tree, env))
        [unit] = report["units"]
        flags = host["PROFILE"]
        check(report["compiler"]["family"] == "cxc" and report["compiler"]["engine"] == "gcc"
              and report["compiler"]["driverSha256"] == sha(compiler)
              and report["compiler"]["frontendSha256"] == selected["frontendSha256"],
              "expected a Linux CXC producer")
        check(unit["label"] == "dev/cxc.cpp" and unit["sourceSha256"] == sha(tree / "dev/cxc.cpp")
              and Path(unit["arguments"][0]).samefile(compiler)
              and not unit["cached"]
              and [a for a in unit["arguments"] if a.startswith("-std=")] == [flags[0]]
              and all(f in unit["arguments"] for f in [*flags, "-DCXC_CROSS_MINGW", "-DCXC_LINK_GNU"]),
              "incorrect cross driver flags")
        linked = [Path(n).name for n in report["links"]["cxc"] if Path(n).parent.name == "cxc-bootstrap"]
        check(linked == inputs["link"], "wrong link inputs for Windows CXC")
        program = Path(report["outputs"]["cxc"]).resolve(strict=True)
        check(program.is_relative_to(tree) and host["describe"](program, work)["target"] == TRIPLE,
              "unexpected cross driver")
        return program, {"sources": {name: sha(tree / name) for name in ["cx.toml", *files]},
                         "object": sha(unit["object"]), "driver": sha(program),
                         "cx": sha(cx), "producer": sha(compiler), "hosted": selected,
                         "crossInputs": pinned, "flags": flags}

    _, first = trial(1)
    exe, second = trial(2)
    check(first == second and host["hosted_inputs"](producer) == selected
          and pinned == cross_inputs(paths),
          "cross driver builds differ")
    output.mkdir(parents=True)
    shutil.copy2(exe, output / "cxc")
    doc = {"schema": "cxc.cross-driver.v1", "target": TRIPLE, "first": first, "second": second}
    (output / "build.json").write_text(json.dumps(doc, indent=2) + "\n")
    print("Windows cross driver", first["driver"])


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--cx", type=Path, required=True)
    ap.add_argument("--sdk", type=Path, required=True, help="Linux CXC seed matching this checkout")
    ap.add_argument("--work", type=Path, required=True, help="work directory used by sdk/build-windows.sh")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args()
    if sys.platform != "linux" or args.out.exists():
        ap.error("select an unused output on Linux")
    paths = args.work.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="cxc-cross-") as tmp:
        build(args.cx.resolve(strict=True), args.sdk.resolve(strict=True),
              paths, Path(tmp), args.out.resolve())
