#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build a movable Linux x64 -> Windows x64 CXC target from an existing GNU cross build."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile

SDK = Path(__file__).resolve().parent
TARGET = "x86_64-w64-mingw32"
VER = "17.0.0"
LIB = Path("lib/gcc") / TARGET / VER
PASS = Path("libexec/gcc") / TARGET / VER
INC = Path("include/c++") / VER


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def save(dest, content):
    dest.write_text(json.dumps(content, sort_keys=True, separators=(",", ":")) + "\n",
                    encoding="utf-8")


def copy(src, dst, native=False):
    dst.parent.mkdir(parents=True, exist_ok=True)
    if native:
        subprocess.run(["strip", "--strip-unneeded", "-o", dst, src], check=True)
        dst.chmod(0o755)
    else:
        shutil.copy2(src, dst)
        dst.chmod(0o644)


def runtime(root, cxc, env):
    # Same translation units and options as the installed Windows bootstrap.
    libraries = {"cxc-freestanding": ("memory", "string"), "cxabi": ("abi", "new", "startup"),
                 "cxrt": ("integer", "host", "sync")}
    with tempfile.TemporaryDirectory() as scratch:
        for name, members in libraries.items():
            for member in members:
                subprocess.run([cxc, "-std=c++29", "--runtime=freestanding", "-nostdinc", "-fno-builtin",
                                "-fno-tree-loop-distribute-patterns", "-O2", "-c",
                                SDK / f"runtime/{member}.cpp", "-o", member + ".o"],
                               cwd=scratch, env=env, check=True)
            subprocess.run([root / TARGET / "bin/ar", "rcsD", root / LIB / f"lib{name}.a",
                            *[m + ".o" for m in members]], cwd=scratch, env=env, check=True)
    for header in (SDK / "runtime/include/cx").iterdir():
        if header.is_file() and header.suffix in {".hpp", ".cppm"}:
            copy(header, root / INC / "cx" / header.name)


def install(work, driver, root):
    win = work / "windows"
    stage = win / "runtime"
    build = json.loads((driver / "build.json").read_bytes())
    if (build["schema"] != "cxc.cross-driver.v1" or build["target"] != TARGET
            or build["first"] != build["second"] or digest(driver / "cxc") != build["first"]["driver"]):
        raise ValueError("expected matching cross driver builds")
    for name in ("dev/cxc.cpp", "dev/cxc_platform.h", "sdk/mingw/cx.toml"):
        if digest(SDK.parent / name) != build["first"]["sources"][name]:
            raise ValueError("cross driver sources changed: " + name)
    driver_code = runpy.run_path(str(SDK / "cross_driver.py"))
    if (build["first"]["crossInputs"] != driver_code["cross_inputs"](work)
            or build["first"]["flags"] != driver_code["host"]["PROFILE"]):
        raise ValueError("rebuild the Windows cross driver with this toolchain")
    root.mkdir(parents=True, exist_ok=False)
    shutil.copytree(stage / TARGET / "include", root / "include",
                    ignore=shutil.ignore_patterns("16.2.0"))
    target = root / TARGET
    target.mkdir()
    (target / "include").symlink_to("../include", target_is_directory=True)
    shutil.copytree(stage / TARGET / "lib", target / "lib", symlinks=True,
                    ignore=shutil.ignore_patterns("*.la", "*.py", "*.dll", "libgfortran*",
                                                   "libquadmath*", "libobjc*", "libgphobos*"))
    shutil.copytree(stage / LIB, root / LIB, ignore=shutil.ignore_patterns("install-tools", "plugin"))
    for name in ("as", "ld", "ar", "ranlib", "nm", "objcopy", "objdump", "readelf",
                 "strip", "windres", "dlltool"):
        copy(stage / TARGET / "bin" / name, target / "bin" / name, True)
    # The bin directory also contains DLLs from the seed. Use the runtime just
    # built for this compiler, with only winpthreads from the MinGW sysroot.
    for name in ("libatomic-1.dll", "libgcc_s_seh-1.dll", "libgomp-1.dll", "libstdc++-6.dll",
                 "libwinpthread-1.dll"):
        directory = "bin" if name == "libwinpthread-1.dll" else "lib"
        copy(stage / TARGET / directory / name, target / "bin" / name)
        (target / "bin" / name).chmod(0o755)
    for name in ("g++", "gcc", "gcov", "cpp"):
        copy(stage / "bin" / (TARGET + "-" + name), root / "bin" / name, True)
    for name in ("cc1", "cc1plus", "collect2", "lto-wrapper", "lto1", "liblto_plugin.so"):
        copy(stage / PASS / name, root / PASS / name, True)
    cxc = root / "bin/cxc"
    shutil.copy2(driver / "cxc", cxc)
    env = dict(os.environ, PATH=str(root / "bin"), LC_ALL="C", SOURCE_DATE_EPOCH="1797120000")
    for key in ("GCC_EXEC_PREFIX", "LIBRARY_PATH", "CPLUS_INCLUDE_PATH", "C_INCLUDE_PATH",
                "CPATH", "COMPILER_PATH", "LD_PRELOAD", "DEPENDENCIES_OUTPUT"):
        env.pop(key, None)
    query = lambda *args: subprocess.check_output([cxc, *args], text=True, env=env).strip()
    if query("-dumpmachine") != TARGET or query("-dumpfullversion") != VER:
        raise ValueError("unexpected cross compiler")
    for name in ("cc1plus", "cc1", "as", "ld"):
        tool = Path(query("-print-prog-name=" + name))
        if not tool.is_absolute() or not tool.resolve(strict=True).is_relative_to(root):
            raise ValueError("non-relocatable cross tool " + str(tool))
    info = json.loads(query("--version", "--json"))
    if info["backend"] != "gcc" or not info["inProcess"] or not info["cross"]:
        raise ValueError("not an in-process CXC cross driver")
    runpy.run_path(str(SDK / "prepare.py"))["install_headers"](work / "gcc", root)
    runtime(root, cxc, env)
    config = root / "share/cxc"
    copy(driver / "build.json", config / "cross-driver.json")
    copy(SDK / "windows-sources.json", config / "windows-sources.json")
    licenses = win / "tools/cross/usr/share/licenses"
    if not licenses.is_dir():
        raise ValueError("missing MinGW notices")
    shutil.copytree(licenses, config / "licenses/mingw")
    for source in [SDK.parent / "NOTICE", SDK.parent / "LICENSE", SDK / "SOURCES.md",
                   SDK / "BUILD.md"]:
        copy(source, config / source.name)
    parts = [cxc, root / PASS / "cc1plus", config / "library.json", config / "gcc-source.json",
             config / "cross-driver.json", *(root / INC / "cx").iterdir(),
             *(root / INC / "cxlib").iterdir(), *(root / LIB).glob("libcx*.a")]
    save(config / "sdk.json", {"schema": "cxc.sdk.v1", "host": "linux", "triple": TARGET,
         "cross": True, "version": info["version"], "frontend": (PASS / "cc1plus").as_posix(),
         "files": {p.relative_to(root).as_posix(): digest(p) for p in parts}})

    # Verify that the selected assembler, C runtime and import libraries produce an actual PE image.
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "check.cpp"
        source.write_text('#include <print>\nint main() { std::println("{}", 42); }\n')
        program = Path(folder) / "check.exe"
        subprocess.run([cxc, source, "--strict", "-std=c++29", "-o", program], env=env, check=True)
        if program.read_bytes()[:2] != b"MZ":
            raise ValueError("unexpected target output")
    return info


def package(root, info):
    files = {}
    for p in sorted(root.rglob("*")):
        name = p.relative_to(root).as_posix()
        if p.is_symlink():
            if p.readlink().is_absolute() or not p.resolve(strict=True).is_relative_to(root):
                raise ValueError("invalid link " + name)
            files[name] = {"link": str(p.readlink())}
        elif p.is_file():
            executable = p.stat().st_mode & 0o111 != 0
            p.chmod(0o755 if executable else 0o644)
            files[name] = {"size": p.stat().st_size, "sha256": digest(p), "executable": executable}
    index = root / "toolchain.json"
    save(index, {"format": "cx-target/1", "platform": "linux-x64", "target": "windows-x64-gnu",
                 "entry": "bin/cxc", "compiler": "cxc " + info["version"],
                 "runner": "external", "triple": TARGET, "files": files})
    return digest(index)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--work", type=Path, required=True, help="work directory from build-windows.sh")
    ap.add_argument("--driver", type=Path, required=True, help="output directory of cross_driver.py")
    ap.add_argument("destination", type=Path)
    args = ap.parse_args()
    dest = args.destination.resolve()
    if sys.platform != "linux" or dest.exists():
        ap.error("select a new target pack directory on Linux")
    with tempfile.TemporaryDirectory(dir=dest.parent) as td:
        stage = Path(td) / "prefix"
        metadata = install(args.work.resolve(strict=True), args.driver.resolve(strict=True), stage)
        checksum = package(stage, metadata)
        stage.rename(dest)
        print(checksum, dest / "toolchain.json")
