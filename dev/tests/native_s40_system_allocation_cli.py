#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare standalone and explicit Linux x86-64 shared allocator bindings."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from native_s40_check import NativeCheck, ROOT, require


def undefined(obj):
    return {line.split()[-1] for line in
            subprocess.check_output(["nm", "-u", obj], text=True).splitlines() if line.strip()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--libc", type=Path, required=True)
    parser.add_argument("--source-headers", action="store_true",
                        help="Test the checkout's unistd.h before SDK installation.")
    args = parser.parse_args()
    source = ROOT / "dev/tests/fixtures/native_system_allocation/main.cpp"
    relative = Path("freestanding-platform/include/unistd.h")
    header = ROOT / "sdk/native-minimal" / relative
    headers = {"unistd.h": header} if args.source_headers else {}
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=headers, edition=29)
    unistd = check.headers / "unistd.h" if headers else check.sysroot / "usr/lib/cxc" / relative
    require(unistd.read_bytes() == header.read_bytes(), "selected unistd.h differs from checkout")
    libc = args.libc.resolve(strict=True)
    shared = f"--native-shared-library={libc}"
    names = {"malloc", "free", "realloc", "calloc", "aligned_alloc"}
    operations = {"cppgm_builtin_operator_" + suffix for suffix in
                  ("new", "delete", "new_array", "delete_array")}
    for mode in ("standalone", "system"):
        system = mode == "system"
        flags = ["-D__CX_NATIVE_SYSTEM_ABI__=1"] if system else []
        obj = check.compile_source(source, mode, required=[unistd], flags=flags)
        symbols = undefined(obj)
        require(names | operations | {"atexit", "__udivti3", "__dso_handle", "__cxa_thread_atexit"}
                <= symbols and ("fork" in symbols) == system, symbols)
        check.link_and_run(mode, [obj, shared] if system else [obj], stdout=b"MTSARG")
        proof = json.loads((check.work / f"{mode}.proof.json").read_text())["proof"]
        require(proof["runtimeWorkerLease"] and proof["runtimeThreadStateTls"]
                and proof["runtimeMappedAllocation"] == (not system)
                and proof["sdkMemoryMembersSelected"] == 1
                and proof["sdkCstdlibMembersSelected"] == int(not system), mode)
        if not system:
            require(not proof.get("sharedImports") and not proof.get("sharedLibraries"), mode)
            archive = Path(proof["sdkCstdlibArchive"])
            decoded = proof["sdkCstdlibMembersDecoded"]
            continue
        libraries = proof["sharedLibraries"]
        require(proof["sharedReadback"] and len(libraries) == 1
                and libraries[0]["path"] == str(libc) and libraries[0]["soname"] == "libc.so.6"
                and libraries[0]["sha256"] == hashlib.sha256(libc.read_bytes()).hexdigest()
                and proof["sdkCstdlibMembersDecoded"] == decoded and decoded > 0
                and proof["sdkCstdlibArchive"] == str(archive), mode)
        imports = {row["name"]: row for row in proof["sharedImports"]}
        require(names | {"fork", "pthread_create", "pthread_join", "__libc_start_main", "exit"}
                <= imports.keys(), imports)
        for name in names:
            version = "GLIBC_2.16" if name == "aligned_alloc" else "GLIBC_2.2.5"
            require(imports[name]["provider"] == 0 and imports[name]["version"] == version, imports[name])

    # Reproduce an invalid mixed heap with the selected standalone implementation.
    # Discover the member by its strong definition, not an archive filename.
    entries = subprocess.check_output(["nm", "-A", "--defined-only", archive], text=True)
    owners = [row[len(str(archive)) + 1:].split(":", 1)[0] for row in entries.splitlines()
              if row.startswith(f"{archive}:") and row.split()[-2:] == ["T", "malloc"]]
    require(len(owners) == 1, owners)
    retained = check.work / "standalone-owner.o"
    retained.write_bytes(subprocess.check_output(["ar", "p", archive, owners[0]]))
    image = check.work / "invalid.app"
    facts = check.work / "invalid.proof.json"
    result = check.run("invalid-link", [*check.base, "--linker=cxclinker", "--link-facts", facts,
                                         shared, obj, retained, "-o", image], expected=1)
    require(b"shared ABI requires libc.so.6 allocation function malloc" in result.stderr and
            not image.exists() and not facts.exists(), "invalid mixed allocator accepted")
    print("rejected mixed allocator")


if __name__ == "__main__":
    main()
