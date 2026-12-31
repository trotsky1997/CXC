#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Explicit Linux system ABI. Link actual glibc, CX IPC and environment consumers."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURES = ROOT / "dev/tests/fixtures/native_linux_system"
CORE = "core/bounded core/bounded_order core/checked_integer_ops core/integer_concept " \
       "core/result core/result_format core/text core/utf8_validation safety"
IPC = CORE + " core/buffer ipc/endpoint"
APP = "app/environment core/owned_text"
SUBJECTS = ("shared_memory", "named_event", "named_mutex", "semaphore")
SYSTEM = {"pthread_create", "pthread_join", "pthread_self", "pthread_equal", "pthread_attr_setstacksize",
          "gettid", "sysconf", "sched_yield", "dlsym", "setenv", "unsetenv", "getenv", "__errno_location"}
DYNAMIC = {"ipc": {"sem_open", "sem_close", "sem_timedwait", "sem_post", "shm_open", "shm_unlink",
                   "pthread_mutexattr_setrobust", "pthread_cond_timedwait", "pthread_mutex_trylock",
                   "pthread_mutex_consistent", "clock_gettime", "__errno_location", "setenv", "unsetenv"},
           "system": SYSTEM, "files": {"renameat2", "unlinkat", "usleep", "dlopen", "dlsym", "dlclose"}}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("compiler", "directory", "cx-root", "libc"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    check.reject_semantic(FIXTURES / "unselected.cpp", "undeclared function name")
    check.base.append("-D__CX_NATIVE_SYSTEM_ABI__=1")
    sdk = check.sysroot / "usr/lib/cxc"
    platform = sdk / "freestanding-platform/include"
    shared = args.libc.resolve(strict=True)
    companion = platform / "cx/native_linux_system.hpp"
    require(companion.read_bytes() == (ROOT / "sdk/runtime/include/cx/native_linux_system.hpp").read_bytes(),
            "system bridge changed")
    for name in ("sched.h", "pthread.h", "semaphore.h", "sys/mman.h", "sys/syscall.h", "unistd.h",
                 "signal.h", "ctime", "elf.h", "sys/user.h", "dlfcn.h"):
        original = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require((platform / name).read_bytes() == original.read_bytes(), f"stale {name}")
    support = args.cx_root.resolve(strict=True) / "support"
    flags = ["-I", str(support)]

    def headers(names):
        return [support / "cx" / f"{n}.hpp" for n in names.split()]

    sources = [support / f"cx/ipc/{n}_linux.cpp" for n in SUBJECTS]
    sources.append(support / "cx/app/environment_native.cpp")
    deps = [headers(IPC + " ipc/" + n) for n in SUBJECTS]
    deps.append([*headers(CORE + " " + APP), support / "cx/app/environment_native.ipp"])
    objects = [check.compile_source(source, flags=flags, required=[companion], external_inputs=external)
               for source, external in zip(sources, deps, strict=True)]
    ipc_deps = headers(IPC + " " + APP + " " + " ".join(f"ipc/{n}" for n in SUBJECTS))
    runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
    reference = check.work / "control"
    reference.mkdir()
    for root in (reference, check.work):
        (root / "old").write_bytes(b"first")
        (root / "new").write_bytes(b"second")
        (root / "empty").mkdir()
    report = {}
    for name, imports in DYNAMIC.items():
        fixture = FIXTURES / (name + ".cpp")
        client = name == "ipc"
        obj = check.compile_source(fixture, flags=flags, required=[companion],
                                   external_inputs=ipc_deps if client else ())
        linked = [obj, *objects] if client else [obj]
        if name == "system":
            image = check.work / "without-libc"
            refusal = check.run("without-libc", [*check.base, "--linker=cxclinker", obj, "-o", image], expected=1)
            require(not image.exists() and b"undefined symbols" in refusal.stderr and
                    b"pthread_create" in refusal.stderr and b"gettid" in refusal.stderr, refusal.stderr)
        control = reference / name
        build = [args.host_cxx, "-std=c++23", "-pthread", "-O0", *flags, str(fixture)]
        if client:
            build.extend(map(str, sources))
        build += ["-o", str(control)]
        subprocess.run(build, check=True, timeout=240)
        result = subprocess.run([*runner, control], cwd=reference, capture_output=True, timeout=30)
        require(result.returncode == 42 and not result.stderr and len(result.stdout) == (168 if name == "system" else 0),
                f"host {name} failed: {result}")
        check.link_and_run(name, [*linked, "--native-shared-library=" + str(shared)], stdout=result.stdout)
        proof = json.loads((check.work / (name + ".proof.json")).read_text())["proof"]
        observed = {row["name"] for row in proof["sharedImports"]}
        require(proof["sharedReadback"] and imports <= observed and "__libc_start_main" in observed,
                f"{name} lacks actual glibc imports {imports - observed}")
        report[name] = {"hostBuild": build, "exit": 42, "targetBytes": proof["executableBytes"],
                        "stdoutSha256": hashlib.sha256(result.stdout).hexdigest(), "imports": sorted(observed)}
    for root in (reference, check.work):
        require((root / "new").read_bytes() == b"first" and (root / "last").read_bytes() == b"second"
                and not (root / "old").exists() and not (root / "empty").exists(), "atomic publication mismatch")
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print("CX shared Linux IPC, thread-local errors, environment and atomic publication passed")


if __name__ == "__main__":
    main()
