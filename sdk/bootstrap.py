#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build two fresh generations of CXC and compare the driver, native engine and objects."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import time
import tomllib

ROOT = Path(__file__).resolve().parents[1]
DEV = ROOT / "dev"
RUNTIME = runpy.run_path(str(ROOT / "sdk/runtime_sources.py"))
CPP2 = runpy.run_path(str(ROOT / "sdk/cpp2_component.py"))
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
    # Compiler temporaries must not mutate the observed source namespace.
    # Keep them in CX's ignored artifact tree, before CX captures that tree.
    temporary = work / ".cx" / "tmp"
    check(not temporary.parent.is_symlink() and not temporary.is_symlink(),
          "indirect compiler temporary directory")
    temporary.mkdir(parents=True, exist_ok=True)
    check(temporary.resolve().is_relative_to(work.resolve()),
          "compiler temporary directory escaped the workspace")
    env.update(TZ="UTC", LC_ALL="C", LANG="C", SOURCE_DATE_EPOCH="1797120000",
               TEMP=str(temporary), TMP=str(temporary), TMPDIR=str(temporary))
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


def hosted_inputs(sdk, verify_index=True):
    """Check the hosted half against this checkout before consuming a seed."""
    expected = runpy.run_path(str(ROOT / "sdk/prepare.py"))["generation"]()
    marker = sdk / "share/cxc/gcc-source.json"
    check(not marker.is_symlink() and json.loads(marker.read_bytes()) == expected,
          "CXC frontend sources changed. Rebuild the hosted SDK from this checkout.")
    triple = "x86_64-w64-mingw32" if WIN else "x86_64-pc-linux-gnu"
    frontend = f"libexec/gcc/{triple}/17.0.0/cc1plus{SUFFIX}"
    runpy.run_path(str(ROOT / "sdk/install_support.py"))["verify_installed"](sdk)
    # C++-only seeds do not consume an earlier Cpp2 translator. If a seed
    # includes one, verify its own sealed identity; final products are always
    # rebuilt from this checkout and checked with current=True below.
    if (sdk / CPP2["MANIFEST"]).exists():
        cpp2_files = CPP2["verify"](sdk)
        if verify_index:
            inventory = json.loads((sdk / "share/cxc/sdk.json").read_bytes())["files"]
            check(all(inventory.get(n) == digest for n, digest in cpp2_files.items()),
                  "changed seed built-in Cpp2 inventory")
    names = {"librarySha256": "share/cxc/library.json",
             "gccSourceSha256": "share/cxc/gcc-source.json",
             "driverInputsSha256": "lib/cxc-bootstrap/inputs.json",
             "frontendSha256": frontend}
    for name in names.values():
        check((sdk / name).is_file() and not (sdk / name).is_symlink()
              and (sdk / name).resolve().is_relative_to(sdk.resolve()), "invalid hosted input " + name)
    hashes = {key: sha(sdk / name) for key, name in names.items()}
    if verify_index:
        index = json.loads((sdk / "share/cxc/sdk.json").read_bytes())
        check(index["schema"] == "cxc.sdk.v1" and index["host"] == TARGET
              and index["triple"] == triple and index["frontend"] == frontend,
              "unexpected hosted compiler layout")
        for key, name in names.items():
            check(index["files"].get(name) == hashes[key], "changed hosted input " + name)
    return hashes


def rebind_producer(sdk, target, backup):
    """Update only the link inputs in a private, possibly older, seed."""
    manifest = sdk / "share/cxc/sdk.json"
    check(manifest.is_file() and not manifest.is_symlink() and
          manifest.resolve().is_relative_to(sdk), "invalid producer inventory")
    inventory = json.loads(manifest.read_bytes())
    files = inventory["files"]
    key = "lib/cxc-bootstrap/inputs.json"
    triple = "x86_64-pc-linux-gnu"
    frontend = "libexec/gcc/" + triple + "/17.0.0/cc1plus"
    required = {key, "bin/" + NAME, "bin/" + NATIVE, frontend, "share/cxc/gcc-source.json"}
    check(TARGET == "linux" and inventory.get("schema") == "cxc.sdk.v1"
          and inventory.get("host") == TARGET and inventory.get("triple") == triple
          and inventory.get("frontend") == frontend
          and isinstance(files, dict) and required <= files.keys(), "unexpected producer inventory")
    for name, digest in files.items():
        f = sdk / name
        check(not Path(name).is_absolute() and ".." not in Path(name).parts
              and Path(name).as_posix() == name and not f.is_symlink() and f.is_file()
              and f.resolve() == f and f.resolve().is_relative_to(sdk)
              and sha(f) == digest, "changed producer input " + name)
    supplied = sdk / "lib/cxc-bootstrap"
    check(not supplied.is_symlink() and supplied.resolve() == supplied,
          "expected private bootstrap directory")
    stage = backup.with_name("new-gnu")
    shutil.copytree(target / "lib/cxc-bootstrap", stage, symlinks=True)
    check(not any(entry.is_symlink() for entry in stage.rglob("*")),
          "unexpected link in staged GNU link inputs")
    supplied.rename(backup)
    stage.rename(supplied)
    files[key] = sha(sdk / key)
    check(files[key] == sha(target / key), "private GNU link inputs changed")
    # Preserve the producer's release, headers and frontend identity. New
    # public headers will first be installed by generation() in the target.
    tmp = manifest.with_suffix(".json.tmp")
    with tmp.open("x", encoding="utf-8", newline="\n") as out:
        json.dump(inventory, out, sort_keys=True, indent=2)
        out.write("\n")
    tmp.replace(manifest)


def validate_inputs(sdk):
    src = sdk / "lib/cxc-bootstrap"
    inputs = json.loads((src / "inputs.json").read_bytes())
    check(inputs.get("schema") == "cxc.bootstrap.inputs.v1" and inputs.get("target") == TARGET,
          "wrong bootstrap data for this system")
    check(len(set(inputs["sources"])) == len(inputs["sources"]) > 0, "invalid native source list")
    check(set(inputs["sha256"]) == set(inputs["link"]) | {"cppgm_builtin_host_config.h"},
          "missing or extra bootstrap inputs")
    for file, expected in inputs["sha256"].items():
        check(Path(file).name == file and (src / file).is_file() and not (src / file).is_symlink()
              and (src / file).resolve().is_relative_to(sdk.resolve()) and sha(src / file) == expected,
              "changed input " + file)
    for name in inputs["sources"]:
        path = Path(name + ".cpp")
        check(not path.is_absolute() and ".." not in path.parts and
              (DEV / "src" / path).is_file(), "invalid source " + name)
    return inputs


def prepare_sdk(sdk, stage):
    def exclude(path, names):
        folder = Path(path)
        if folder == sdk / "bin":
            return [NAME, NATIVE]
        if folder == sdk / "libexec/cxc":
            return ["cppfront" + SUFFIX]
        if folder == sdk / "share/cxc":
            return ["cpp2.json"]
        if folder.parent.parent == sdk / "lib/gcc" and folder.name == "17.0.0":
            return ["libcxc-freestanding.a", "libcxabi.a", "libcxrt.a"]
        return []
    shutil.copytree(sdk, stage, symlinks=not WIN, ignore=exclude)
    check(not (stage / "bin" / NAME).exists(), "copied an old compiler")


def source_fingerprint(root):
    groups = (["cx.toml", "sdk/packages", "sdk/runtime", "sdk/libstdcxx/cxlib", "sdk/frontends/cpp2", "dev/src",
               "dev/cppgm.cpp", "dev/cxc.cpp", "dev/cxc.manifest", "dev/cxc_platform.h"])
    files = {}
    for name in groups:
        source = root / name
        for p in sorted(source.rglob("*")) if source.is_dir() else [source]:
            rel = p.relative_to(root)
            if any(x in rel.parts for x in (".cx", "__pycache__", "gcm.cache", ".git")):
                continue
            if p.is_symlink():
                raise ValueError("linked source input " + str(rel))
            if p.is_dir():
                continue
            if name not in ("sdk/libstdcxx/cxlib", "sdk/frontends/cpp2") and p.suffix not in {".cpp", ".cc", ".h", ".hpp", ".in", ".inc", ".ipp", ".manifest", ".def",
                                ".tpp", ".cppm", ".toml", ".json", ".c", ".ixx"}:
                continue
            if not p.is_file() or p.is_symlink():
                raise ValueError("invalid source input " + str(rel))
            with p.open("rb") as stream:
                files[rel.as_posix()] = hashlib.file_digest(stream, "sha256").hexdigest()
    return hashlib.sha256(json.dumps(files, sort_keys=True, separators=(",", ":")).encode()).hexdigest()


def checkout(work):
    """Materialize only declared source inputs, never an old cache or generated host header."""
    for name in ["cx.toml", "dev/cppgm.cpp", "dev/cxc.cpp", "dev/cxc.manifest"]:
        target = work / name
        target.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(ROOT / name, target)
    for header in DEV.glob("*.h"):
        if header.name != "cppgm_builtin_host_config.h":
            shutil.copyfile(header, work / "dev" / header.name)
    for name in ["dev/src", "sdk/packages", "sdk/runtime", "sdk/libstdcxx/cxlib", "sdk/frontends/cpp2"]:
        shutil.copytree(ROOT / name, work / name,
                        ignore=shutil.ignore_patterns(".cx", "cx.lock", "gcm.cache", "*.o", "*.gch"))


PROFILE = ["-std=c++29", "-fmodules", "-freflection", "-fcontracts",
           "-fcontract-evaluation-semantic=enforce", "-fpattern-matching"]


def compile_workspace(cx, compiler, work, inputs, options, env):
    cx_hash, cc_hash = sha(cx), sha(compiler)
    env["CX_CXC"] = str(compiler)
    for key in ("CX_CXX", "CX_COMPILER", "CX_CXC_BACKEND", "CX_ARTIFACT_ROOT"):
        env.pop(key, None)
    cmd = [cx, "build", "--workspace", "--compiler", "cxc", "--release", "--offline",
           "--rebuild", "--json", "-j", str(options.jobs)]
    runtime = RUNTIME["sources"](work)
    engine = {}
    for target in ("libcxc", "cxclinker"):
        manifest = work / "sdk/packages" / target / "cx.toml"
        engine[target] = tomllib.loads(manifest.read_text(encoding="utf-8"))["native"]["sources"]
    native_sources = ["dev/cppgm.cpp"] + ["dev/src/" + n + ".cpp" for n in inputs["sources"]]
    driver_sources = ["dev/cxc.cpp", "dev/src/support/memory/compiler_heap.cpp"]
    check(sorted(engine["libcxc"] + engine["cxclinker"] + driver_sources[1:]) == sorted(native_sources),
          "compiler, driver and linker do not partition the recorded CXC source set")
    expected = {**engine, "cxc": driver_sources, "cxc-native": driver_sources,
                "cxc-cpp2": ["sdk/frontends/cpp2/source/cppfront.cpp"], **runtime}
    print(f"Building {sum(map(len, expected.values()))} units using {cx} and {compiler}", flush=True)
    result = subprocess.run(cmd, cwd=work, env=env, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode:
        raise RuntimeError(f"cx build failed ({result.returncode})\n" +
                           (result.stderr[-3000:] + result.stdout[-4000:]).decode(errors="replace"))
    report = json.loads(result.stdout)
    check(sha(cx) == cx_hash and sha(compiler) == cc_hash, "a producer changed during the build")
    cc = report["compiler"]
    check(cc["family"] == "cxc" and cc["engine"] == "gcc" and cc["driverSha256"] == cc_hash,
          "wrong hosted driver")
    check(set(report["outputs"]) == set(expected), "missing CX workspace target")
    check(report["compiled"] == len(report["units"]) == sum(map(len, expected.values()))
          and report["cached"] == 0, "expected a clean compilation of every source")
    objects = []
    for unit in report["units"]:
        pkg, source, args = unit["package"], unit["label"], unit["arguments"]
        check(source in expected[pkg], "unexpected compilation " + source)
        expected[pkg].remove(source)
        check(not unit["cached"] and all(flag in args for flag in PROFILE)
              and [f for f in args if f.startswith("-std=")] == [PROFILE[0]]
              and "-O2" in args and Path(args[0]).samefile(compiler), "wrong dialect or compiler for " + source)
        check(unit["sourceSha256"] == sha(work / source), "changed source " + source)
        objects.append({"name": pkg + "/" + source, "source": source,
                        "sourceSha256": unit["sourceSha256"], "sha256": sha(unit["object"])})
    check(not any(expected.values()), "incomplete CX source set")
    links = report["links"]
    for pkg in (*RUNTIME["NAMES"], "libcxc", "cxclinker"):
        archive = "libcxc.a" if pkg == "libcxc" else "lib" + pkg + ".a"
        check(Path(report["outputs"][pkg]).name == archive and links[pkg][1] == "rcsD"
              and len(links[pkg]) == 3 + sum(u["package"] == pkg for u in report["units"]),
              "incomplete deterministic archive " + pkg)
        if WIN:
            check(Path(links[pkg][0]).samefile(compiler.parent / "ar.exe"),
                  "expected the COFF archiver from this CXC installation")
    for pkg in ("cxc", "cxc-native"):
        check(Path(links[pkg][0]).samefile(compiler), "unexpected linker driver for " + pkg)
        archives = [report["outputs"][name] for name in ("libcxc", "cxclinker", "libcxc")]
        check([a for a in links[pkg] if a in archives] == archives,
              "incorrect archive order for " + pkg)
    check("-DCXC_LINK_GNU" in next(u["arguments"] for u in report["units"] if u["package"] == "cxc"),
          "GNU entry point missing")
    gnu = [Path(n).name for n in links["cxc"] if Path(n).parent.name == "cxc-bootstrap"]
    check(gnu == [n for n in inputs["link"] if n != "manifest.o"], "GNU input order differs")
    return report, {"command": list(map(str, cmd)), "cx": cx_hash, "producer": cc_hash, "backend": cc["engine"],
                    "frontend": cc["frontendSha256"], "flags": PROFILE,
                    "lockSha256": sha(work / "cx.lock"), "compiled": len(objects), "cached": 0,
                    "objects": sorted(objects, key=lambda obj: obj["name"])}


def generation(previous, dest, inputs, options, fresh=False):
    start = time.perf_counter()
    compiler = previous / "bin" / NAME
    version = describe(compiler, dest.parent)
    check(version["backend"] == "gcc", "hosted CXC seed required")
    hosted = hosted_inputs(dest, False) if fresh else hosted_inputs(previous)
    if not fresh:
        prepare_sdk(previous, dest)
    work = options.out / (dest.name + "-workspace")
    fingerprint = source_fingerprint(ROOT)
    checkout(work)
    check(fingerprint == source_fingerprint(work), "CXC checkout is incomplete")
    env = runtime_env(compiler, work)
    report, proof = compile_workspace(options.cx, compiler, work, inputs, options, env)
    # Both applications link these two libraries in-process. Record their
    # identities without installing additional copies in the application kit.
    proof["compilerLibraries"] = {
        name: sha(report["outputs"][name]) for name in ("libcxc", "cxclinker")}
    products = {}
    runtime = Path("lib/gcc") / report["compiler"]["triple"] / report["compiler"]["engineVersion"]
    for alias, relative in (("cxc", Path("bin") / NAME), ("cxc-native", Path("bin") / NATIVE),
                            *((n, runtime / ("lib" + n + ".a")) for n in RUNTIME["NAMES"])):
        out = dest / relative
        product = Path(report["outputs"][alias])
        check(product.is_file() and not product.is_symlink() and
              product.resolve().is_relative_to(work.resolve()), "product outside CX workspace")
        tmp = out.with_name(out.name + ".new")
        shutil.copy2(product, tmp)
        tmp.replace(out)
        products[relative.name] = sha(out)
        if alias in ("cxc", "cxc-native"):
            cap = describe(out, work)
            check(cap["backend"] == ("gcc" if alias == "cxc" else "native"), "wrong engine")
    inc = dest / "include/c++" / report["compiler"]["engineVersion"] / "cx"
    inc.mkdir(parents=True, exist_ok=True)
    public = work / "sdk/runtime/include/cx"
    for source in sorted(public.iterdir()):
        check(source.is_file() and source.suffix in {".cppm", ".hpp"} and not source.is_symlink(),
              "unexpected runtime input " + str(source))
        header = inc / source.name
        tmp = header.with_name(header.name + ".new")
        shutil.copyfile(source, tmp)
        tmp.replace(header)
        products[header.name] = sha(header)
    frontend = Path(report["outputs"]["cxc-cpp2"])
    check(frontend.is_file() and not frontend.is_symlink()
          and frontend.resolve().is_relative_to(work.resolve()), "Cpp2 product outside workspace")
    proof["cpp2"] = CPP2["workspace_receipt"](report, options.cx, compiler, work,
                                                   proof["cx"], proof["command"])
    component = CPP2["install"](dest, frontend, TARGET, proof["cpp2"])
    products["cppfront" + SUFFIX] = component["files"][CPP2["executable"](TARGET)]
    subprocess.run([sys.executable, "-I", ROOT / "sdk/describe_sdk.py", dest], check=True)
    new = dest / "bin" / NAME
    test_env = runtime_env(new, work)
    run([new, *PROFILE, ROOT / "sdk/tests/hosted/match_basic.cpp",
         "-o", "check" + SUFFIX], work, test_env)
    run([work / ("check" + SUFFIX)], work, test_env)
    for binary in [new, dest / "bin" / NATIVE]:
        run([binary, "--backend=native", "--emit-lowir", ROOT / "sdk/tests/special/bare.cpp",
             "-o", "test.ir"], work, test_env)
        check((work / "test.ir").stat().st_size > 0, "empty LowIR")
        (work / "test.ir").unlink()
        # The parser must unwind through native engine frames into the driver's
        # diagnostic handler. A PE with corrupt .pdata can pass the positive test.
        rejected = subprocess.run(
            [binary, "--backend=native", "-std=c++29", "-O2", "-c",
             ROOT / "sdk/tests/common/bad_unknown.cpp", "-o", "invalid.o"],
            cwd=work, env=test_env, capture_output=True, timeout=120)
        check(rejected.returncode == 1 and b"jump label does not name" in rejected.stderr and
              not (work / "invalid.o").exists(), "native diagnostic did not unwind correctly")
    print(f"{dest.name} {products}", flush=True)
    check(fingerprint == source_fingerprint(work), "CXC inputs changed during compilation")
    check(hosted == hosted_inputs(dest), "hosted compiler inputs changed while building CXC")
    check(fresh or proof["frontend"] == hosted["frontendSha256"],
          "CXC used a different hosted frontend")
    proof.update(sourceSha256=fingerprint, hosted=hosted, products=products,
                 seconds=round(time.perf_counter() - start, 3))
    return proof


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--sdk", required=True, type=Path, help="complete CXC prefix, including lib/cxc-bootstrap")
    ap.add_argument("--out", required=True, type=Path, help="new directory outside the SDK")
    ap.add_argument("--jobs", "-j", type=int, default=4)
    ap.add_argument("--cx", type=Path, required=True, help="CX executable for the C++29 workspace")
    ap.add_argument("--single", action="store_true", help="one generation for the joint CX+CXC bootstrap")
    ap.add_argument("--fresh-gnu", type=Path, help="new GNU install in a full Linux bootstrap")
    ap.add_argument("--test", action="store_true", help="run the CXC suite after comparing generations")
    opts = ap.parse_args()
    opts.cx = opts.cx.resolve(strict=True)
    sdk = opts.sdk.resolve(strict=True)
    out = opts.out.resolve()
    if sdk in out.parents or out == sdk or out.exists() or not 1 <= opts.jobs <= 256:
        ap.error("choose a new output outside the SDK and a positive job limit up to 256")
    opts.out = out
    if opts.fresh_gnu:
        target = opts.fresh_gnu.resolve(strict=True)
        # Full bootstrap makes a private copy of the producer. Never rewrite an installed SDK.
        check(not WIN and sdk == out.parent.parent / "producer"
              and target == out.parent / "stage/opt/cxc"
              and not (target / "bin" / NAME).exists(), "unexpected full-bootstrap layout")
        inputs = validate_inputs(target)
        out.mkdir(parents=True)
        rebind_producer(sdk, target, out / "previous-gnu")
        stage = generation(sdk, target, inputs, opts, fresh=True)
        (out / "generation.json").write_text(json.dumps(stage, indent=2) + "\n", encoding="utf-8")
        return
    data = validate_inputs(sdk)
    out.mkdir(parents=True)
    record = {"schema": "cxc.bootstrap.v2", "host": sys.platform, "opt": "-O2", "cpp": 29,
              "seed": sha(sdk / "bin" / NAME), "inputs": sha(sdk / "lib/cxc-bootstrap/inputs.json"),
              "reused": ["hosted GCC passes", "GNU driver link inputs", "target system libraries"],
              "stages": [], "identical": False}
    report = out / "bootstrap.json"

    def save():
        report.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    save()
    previous = sdk
    for i in ((1,) if opts.single else (1, 2)):
        stage = out / f"stage{i}"
        record["stages"].append(generation(previous, stage, data, opts))
        save()
        previous = stage
    if opts.single:
        return
    a, b = record["stages"]
    record["differentObjects"] = [x["name"] for x, y in zip(a["objects"], b["objects"]) if x != y]
    record["identical"] = (not record["differentObjects"] and a["products"] == b["products"]
                           and a["compilerLibraries"] == b["compilerLibraries"]
                           and a["sourceSha256"] == b["sourceSha256"] and a["hosted"] == b["hosted"]
                           and a["products"][NAME] == b["producer"])
    save()
    check(record["identical"], f"generations differ, see {report}")
    if opts.test:
        subprocess.run([sys.executable, "-I", ROOT / "sdk/tests/run.py", "--cxc",
                        previous / "bin" / NAME, "--jobs", str(opts.jobs), "--opt=-O2",
                        "--json", out / "tests.json"], check=True)
        record["tests"] = sha(out / "tests.json")
        save()
    print(f"Both compiler generations match. See {report}", flush=True)


if __name__ == "__main__":
    main()
