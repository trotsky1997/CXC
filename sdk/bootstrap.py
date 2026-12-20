#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build two fresh generations of CXC and compare the driver, native engine and objects."""

import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
DEV = ROOT / "dev"
WIN = os.name == "nt"
SUFFIX = ".exe" if WIN else ""
TARGET = "windows" if WIN else "linux"
NAME = "cxc" + SUFFIX
NATIVE = "cxc-native" + SUFFIX


def sha(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def check(ok, message):
    if not ok:
        raise ValueError(message)


def runtime_env(compiler, work):
    env = dict(os.environ)
    for key in ("LIBRARY_PATH", "CPLUS_INCLUDE_PATH", "CPATH", "C_INCLUDE_PATH",
                "COMPILER_PATH", "GCC_EXEC_PREFIX", "DEPENDENCIES_OUTPUT", "GCC_COLORS"):
        env.pop(key, None)
    env.update(TZ="UTC", LC_ALL="C", LANG="C", SOURCE_DATE_EPOCH="1797120000",
               TEMP=str(work), TMP=str(work), TMPDIR=str(work))
    env["PATH"] = str(compiler.parent) + os.pathsep + env.get("PATH", "")
    if not WIN:
        env["LD_LIBRARY_PATH"] = str(compiler.parent.parent / "lib64")
    return env


def run(cmd, cwd, env):
    p = subprocess.run(cmd, cwd=cwd, env=env, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=900)
    if p.returncode:
        raise RuntimeError(f"{cmd[0]} {cmd[1:]} exited {p.returncode}\n" +
                           (p.stdout + p.stderr)[-6000:].decode(errors="replace"))
    return p.stdout


def describe(exe, cwd):
    env = runtime_env(exe, cwd)
    v = json.loads(run([exe, "--version", "--json"], cwd, env))
    check(v["driver"] == "cxc" and v["inProcess"] and Path(v["executable"]).samefile(exe),
          "not a CXC driver")
    return v


def validate_inputs(sdk):
    src = sdk / "lib/cxc-bootstrap"
    inputs = json.loads((src / "inputs.json").read_bytes())
    check(inputs["schema"] == "cxc.bootstrap.inputs.v1" and inputs["target"] == TARGET,
          "wrong bootstrap data for this system")
    check(len(set(inputs["sources"])) == len(inputs["sources"]) > 0, "invalid native source list")
    check(set(inputs["sha256"]) == set(inputs["link"]) | {"cppgm_builtin_host_config.h"},
          "missing or extra bootstrap inputs")
    for file, expected in inputs["sha256"].items():
        check(Path(file).name == file and sha(src / file) == expected, "changed input " + file)
    for name in inputs["sources"]:
        path = Path(name + ".cpp")
        check(not path.is_absolute() and ".." not in path.parts and
              (DEV / "src" / path).is_file(), "invalid source " + name)
    return inputs


def prepare_sdk(sdk, stage):
    def exclude(path, names):
        return [NAME, NATIVE] if Path(path) == sdk / "bin" else []
    shutil.copytree(sdk, stage, symlinks=not WIN, ignore=exclude)
    check(not (stage / "bin" / NAME).exists(), "copied an old compiler")


def generation(previous, dest, inputs, options):
    start = time.perf_counter()
    compiler = previous / "bin" / NAME
    version = describe(compiler, dest.parent)
    check(version["backend"] == "gcc", "hosted CXC seed required")
    prepare_sdk(previous, dest)
    obj = dest.with_name(dest.name + "-objects")
    obj.mkdir()
    env = runtime_env(compiler, obj)
    libs = previous / "lib/cxc-bootstrap"
    common = ["--backend=gcc", "-std=gnu++11", options.opt, "-g0", "-fno-strict-aliasing",
              "-DCPPGM_TELEMETRY_ENABLED=0", "-I" + (DEV / "src").as_posix(),
              "-I" + libs.as_posix(), "-ffile-prefix-map=" + DEV.as_posix() + "=/cxc/dev",
              "-ffile-prefix-map=" + previous.as_posix() + "=/cxc/sdk",
              "-ffile-prefix-map=" + obj.as_posix() + "=/cxc/obj"]
    if WIN:
        common.extend(["-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", "-D_FILE_OFFSET_BITS=64"])
    units = [("cxc.cpp", ["-DCXC_LINK_GNU"]), ("cxc.cpp", []),
             ("cppgm.cpp", ["-Dmain=cxc_native_main"])]
    units += [("src/" + name + ".cpp", []) for name in inputs["sources"]]

    def compile_unit(item):
        number, (source, definitions) = item
        output = obj / f"{number:04d}.o"
        cmd = [compiler, *common, *definitions, "-frandom-seed=cxc-" + str(number),
               "-c", source, "-o", output.as_posix()]
        run(cmd, DEV, env)
        return {"name": output.name, "source": source, "sha256": sha(output)}

    print(f"{dest.name} compiling {len(units)} units with {compiler}", flush=True)
    objects = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=options.jobs) as pool:
        results = [pool.submit(compile_unit, job) for job in enumerate(units)]
        try:
            for i, result in enumerate(results, 1):
                objects.append(result.result())
                if i % 64 == 0:
                    print(f"{dest.name} {i}/{len(results)}", flush=True)
        except BaseException:
            for result in results:
                result.cancel()
            raise

    names = [r["name"] for r in objects]
    gnu = list(inputs["link"])
    check(gnu[0] == "gnu_main.o", "wrong GNU entry point")
    resource = ["manifest.o"] if WIN else []
    if WIN:
        gnu.remove("manifest.o")
    for file in inputs["link"]:
        shutil.copyfile(libs / file, obj / file)
    link = ["--backend=gcc", "-std=gnu++11", "-s", "-no-pie", "-static-libstdc++", "-static-libgcc"]
    if WIN:
        link += ["-static", "-municode", "-Wl,--stack,16777216,--no-insert-timestamp"]
    products = {}
    for driver, files in (
        (NAME, [names[0], names[2], gnu[0]] + names[3:] + resource + gnu[1:]),
        (NATIVE, names[1:] + resource),
    ):
        out = dest / "bin" / driver
        # Relative object names keep even the full Windows link within CreateProcess bounds.
        extra = ["-lws2_32"] if WIN and driver == NAME else []
        run([compiler, *link, "-o", out.as_posix(), *files, *extra], obj, env)
        cap = describe(out, obj)
        check(cap["backend"] == ("gcc" if driver == NAME else "native"), "wrong engine")
        products[driver] = sha(out)
    subprocess.run([sys.executable, "-I", ROOT / "sdk/describe_sdk.py", dest], check=True)
    new = dest / "bin" / NAME
    test_env = runtime_env(new, obj)
    run([new, "--experimental=pattern-matching", ROOT / "sdk/tests/hosted/match_basic.cpp",
         "-o", "check" + SUFFIX], obj, test_env)
    run([obj / ("check" + SUFFIX)], obj, test_env)
    for binary in [new, dest / "bin" / NATIVE]:
        run([binary, "--backend=native", "--emit-lowir", ROOT / "sdk/tests/special/bare.cpp",
             "-o", "test.ir"], obj, test_env)
        check((obj / "test.ir").stat().st_size > 0, "empty LowIR")
        (obj / "test.ir").unlink()
    print(f"{dest.name} {products}", flush=True)
    return {"producer": sha(compiler), "backend": version["backend"], "products": products,
            "compiled": len(objects), "cached": 0, "objects": objects,
            "seconds": round(time.perf_counter() - start, 3)}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--sdk", required=True, type=Path, help="complete CXC prefix, including lib/cxc-bootstrap")
    ap.add_argument("--out", required=True, type=Path, help="new directory outside the SDK")
    ap.add_argument("--jobs", "-j", type=int, default=4)
    ap.add_argument("--opt", choices=("-O0", "-O1", "-O2", "-O3", "-Os"), default="-O2")
    ap.add_argument("--test", action="store_true", help="run the CXC suite after comparing generations")
    opts = ap.parse_args()
    sdk = opts.sdk.resolve(strict=True)
    out = opts.out.resolve()
    if sdk in out.parents or out == sdk or out.exists() or not 1 <= opts.jobs <= 256:
        ap.error("choose a new output outside the SDK and a positive job limit up to 256")
    data = validate_inputs(sdk)
    out.mkdir(parents=True)
    record = {"schema": "cxc.bootstrap.v1", "host": sys.platform, "opt": opts.opt,
              "seed": sha(sdk / "bin" / NAME), "inputs": sha(sdk / "lib/cxc-bootstrap/inputs.json"),
              "reused": ["hosted GCC passes", "GNU driver link inputs", "target system libraries"],
              "stages": [], "identical": False}
    report = out / "bootstrap.json"

    def save():
        report.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    save()
    previous = sdk
    for i in (1, 2):
        stage = out / f"stage{i}"
        record["stages"].append(generation(previous, stage, data, opts))
        save()
        previous = stage
    a, b = record["stages"]
    record["differentObjects"] = [x["name"] for x, y in zip(a["objects"], b["objects"]) if x != y]
    record["identical"] = (not record["differentObjects"] and a["products"] == b["products"]
                           and a["products"][NAME] == b["producer"])
    save()
    check(record["identical"], f"generations differ, see {report}")
    if opts.test:
        subprocess.run([sys.executable, "-I", ROOT / "sdk/tests/run.py", "--cxc",
                        previous / "bin" / NAME, "--jobs", str(opts.jobs), "--opt=" + opts.opt,
                        "--json", out / "tests.json"], check=True)
        record["tests"] = sha(out / "tests.json")
        save()
    print(f"Both compiler generations match. See {report}", flush=True)


if __name__ == "__main__":
    main()
