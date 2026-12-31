#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify the CXC, GPU-stage, interpreter and runtime CX workspace inventories."""
import difflib
from pathlib import Path
import runpy
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parents[1]
TOOLS = {"cxc-interpreter", "cxc-repl", "cxc-gpu-stage"}
EXAMPLES = {"cxc-interpreter-" + name for name in (
    "packet", "owned-session", "owned-session-cpp2", "callbacks", "function", "static-session")}
DRIVERS = ["dev/cxc.cpp", "dev/src/support/memory/compiler_heap.cpp"]
OVERLAYS = frozenset("""
    algorithm any array barrier bit bitset cctype cerrno charconv chrono cmath complex
    condition_variable cstdio cstdlib cstring ctime cuchar cwchar cwctype deque expected
    filesystem flat_map flat_set format forward_list fstream functional future generator
    hive inplace_vector iomanip ios iosfwd iostream istream latch linalg list locale math.h
    mdspan memory memory_resource mutex numbers numeric optional ostream print queue random
    ranges ratio regex semaphore shared_mutex source_location span spanstream sstream stack
    stdbit.h stdckdint.h stdexcept stdio.h stdlib.h stop_token streambuf string string.h
    string_view strings.h syncstream system_error thread time.h uchar.h unordered_map
    unordered_set valarray variant vector wctype.h
""".split())


def check(condition, message):
    if not condition:
        raise ValueError(message)


def same_inventory(expected, actual, label):
    if sorted(expected) != sorted(actual):
        diff = difflib.unified_diff(sorted(expected), sorted(actual), label, "CX", lineterm="")
        raise ValueError("\n".join(diff))


def runtime_inventory(root):
    runtime = runpy.run_path(str(ROOT / "sdk/runtime_sources.py"))
    units = runtime["sources"](root)
    installer = runpy.run_path(str(ROOT / "sdk/install_native_minimal.py"))
    groups = ("STDIO", "CSTDLIB", "PLATFORM", "WORKER", "SYSTEM_ERROR", "FS_PATHS")
    minimal = {Path(source).stem for key in groups for source, _ in installer[key + "_MEMBERS"]}
    # These four components are each installed from a single source file.
    minimal.update(("native_output", "native_process_linux", "native_memory_allocation", "native_stdexcept"))
    cross = {Path(source).stem for files in units.values() for source in files}
    same_inventory(minimal - cross, runtime["NATIVE_ONLY"], "Native-only runtime sources")
    return units


def package_sources(root, key, folder):
    config = tomllib.loads((root / folder / "cx.toml").read_text(encoding="utf-8"))
    pkg, native = config["package"], config["native"]
    check(pkg["name"] == key and pkg["cpp"] == 29, f"{key}: package identity or C++ edition")
    check(config["toolchain"] == {"compiler": "cxc", "channel": "preview"}, f"{key}: toolchain")
    if key in TOOLS:
        check(native["kind"] == "app" and native["output"] == key and
              config["dependencies"] == {"libcxc": "workspace"}, f"{key}: tool graph")
    elif key in EXAMPLES:
        check(native["kind"] == "app" and config["execution"]["mode"] == "interpret",
              f"{key}: interpreter example")
    else:
        needs = config["requires"]
        check(native["modules"] and needs["reflection"] and needs["contracts"] and
              {"P2688R7", "P2841R7", "P2996R13", "P3097R3"} <= set(needs["proposals"]),
              f"{key}: compiler profile")
    if key in ("cxc", "cxc-native"):
        check(native["kind"] == "app" and native["sources"] == DRIVERS and
              config["dependencies"] == {"libcxc": "workspace", "cxclinker": "workspace"} and
              native["link-order"] == ["libcxc", "cxclinker", "libcxc"], f"{key}: driver graph")
    sources = native["sources"]
    check(len(sources) == len(set(sources)) > 0, f"{key}: missing or duplicate unit")
    for name in sources:
        path = root / name
        check(path.is_file() and path.resolve(strict=True) == path and
              path.relative_to(root).as_posix() == name, f"{key}: invalid input {name}")
    return sources


def check_headers(root):
    headers = root / "sdk/runtime/include/cx"
    modules = {"runtime", "testing", "net", "http", "async", "process", "json"}
    same_inventory(modules | {"std"}, [p.stem for p in headers.glob("*.cppm")], "SDK modules")
    check("export module std;" in (headers / "std.cppm").read_text(encoding="utf-8"), "std module")
    for header in ("std.hpp", "memory.hpp", "string.hpp", "vector.hpp", "ranges.hpp", "decimal.hpp",
                   "print.hpp", "thread.hpp", "mutex.hpp", "condition_state.hpp", "condition_variable.hpp",
                   "latch.hpp", "barrier.hpp"):
        check((headers / header).is_file(), "missing " + header)
    interface = root / "sdk/libstdcxx/cxlib"
    same_inventory(OVERLAYS, [p.name for p in interface.iterdir()], "standard overlays")
    for path in interface.iterdir():
        check(path.is_file() and not path.is_symlink(), "invalid overlay " + path.name)
    for name in modules:
        text = (headers / (name + ".cppm")).read_text(encoding="utf-8")
        check(f"export module cx.{name};" in text, name + " module declaration")
        header = ("freestanding" if name == "runtime" else name) + ".hpp"
        check((headers / header).is_file(), "missing " + header)


def make_sources(root, variable):
    recipe = "inputs:\n\t@printf '%s\\n' $(" + variable + ")\n"
    result = subprocess.run(["make", "--no-print-directory", "-s", "-f", "frontend_source_sets.mk",
                             "-f", "gpu_compile.mk", "-f", "-", "inputs"], cwd=root / "dev",
                            input=recipe, text=True, capture_output=True, check=True)
    return result.stdout.splitlines()


def check_engine(root, files):
    compiler = ["dev/cppgm.cpp"] + ["dev/src/" + n + ".cpp" for n in make_sources(root, "CXC_NATIVE_SOURCE_IDS")]
    actual = files["libcxc"] + files["cxclinker"] + files["cxc"][1:]
    same_inventory(compiler, actual, "CXC_NATIVE_SOURCE_IDS")
    check(len(set(actual)) == len(actual), "overlapping engine and driver sources")
    # Make compiles a one-line wrapper. The CX library owns its included .cpp.
    gpu_dir = "dev/src/gpu_compile/"
    wrapper = gpu_dir + "lexical_state_columns_host.cpp"
    check((root / wrapper).read_text().strip() == '#include "lexical_state_columns.cpp"',
          "GPU lexical-state wrapper is no longer a direct include")
    gpu = {"dev/src/" + n + ".cpp" for n in make_sources(root, "GPU_STAGE_PRODUCT_SOURCES")}
    gpu.remove(wrapper)
    gpu.update({gpu_dir + "lexical_state_columns.cpp", gpu_dir + "stage_main.cpp"})
    for name in make_sources(root, "GPU_LEXICAL_DUAL_KERNELS"):
        unit = gpu_dir + "native_" + name.removeprefix("lexical_") + "_cpu.cpp"
        check(f'#include "{name}.cu"' in (root / unit).read_text(), "GPU CPU wrapper " + unit)
        gpu.add(unit)
    same_inventory(gpu - set(files["libcxc"]), files["cxc-gpu-stage"], "GPU stage standalone sources")
    model = {"dev/src/" + n + ".cpp" for n in make_sources(root, "CXC_INTERPRETER_MODEL_SOURCE_IDS")}
    check(model <= set(files["libcxc"]), "interpreter model missing from libcxc")
    for name, entry in (("interpreter", "main"), ("repl", "repl_main")):
        engine = make_sources(root, "CXC_" + name.upper() + "_SOURCE_IDS")
        expected = ["dev/src/interpreter/" + entry + ".cpp"] + ["dev/src/" + n + ".cpp" for n in engine]
        same_inventory(expected, files["cxc-" + name], name + " executable")
    return len(compiler) + 1


def main():
    data = tomllib.loads((ROOT / "cx.toml").read_text(encoding="utf-8"))
    check(data["policy"] == {"default-cpp": 29, "allowed-cpp": [29]}, "C++ policy")
    check(data["workspace"]["default"] == "cxc", "default driver")
    members = data["workspace"]["members"]
    units = runtime_inventory(ROOT)
    core = {"libcxc", "cxclinker", "cxc", "cxc-native", "cxc-cpp2", *units}
    same_inventory(core | TOOLS | EXAMPLES, members, "workspace members")
    files = {key: package_sources(ROOT, key, folder) for key, folder in members.items()}
    check(files["cxc-cpp2"] == ["sdk/frontends/cpp2/source/cppfront.cpp"], "Cpp2 frontend")
    runpy.run_path(str(ROOT / "sdk/cpp2_component.py"))["sources"]()
    check(all(files[key] == value for key, value in units.items()), "cross-SDK archive inventory")
    check_headers(ROOT)
    count = check_engine(ROOT, files)
    print(f"{count} driver and engine units, {sum(map(len, files.values()))} source entries, "
          f"{len(members)} CX targets, {len(OVERLAYS)} standard overlays")


if __name__ == "__main__":
    main()
