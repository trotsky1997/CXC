#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compile and run the real S40 driver providers with a selected Native CXC."""
import argparse
import os
from pathlib import Path

from native_s40_check import NativeCheck, ROOT

SRC = ROOT / "dev/src"
TESTS = ROOT / "dev/tests/fixtures/native_driver_environments"
SUITES = {
    "link": (SRC / "driver/host_link.cpp", TESTS / "host_link.cpp"),
    "identity": (TESTS / "path_identity.cpp",),
    "target": (SRC / "driver/aarch64_environment.cpp", SRC / "driver/wasm_environment.cpp",
               SRC / "driver/integer_predefines.cpp", SRC / "types/fundamental_type.cpp",
               SRC / "driver/host_environment.cpp", TESTS / "target.cpp"),
}
ROLES = {
    SRC / "driver/host_link.cpp": ("_ZN6driver22parse_host_link_optionERKSt6vectorISsSaISsEERmmPNS_15HostLinkOptionsE",),
    SRC / "driver/host_environment.cpp": (
        "_ZN6driver20add_host_environmentER19PreprocessorOptionsN12target_model6TargetENS_16StandardIncludesERKSsRSs",
        "_ZN6driver28configure_target_environmentER19PreprocessorOptionsN12target_model6TargetEb",
        "_ZN6driver19prune_include_pathsER19PreprocessorOptions"),
    SRC / "driver/aarch64_environment.cpp": (
        "_ZN6driver19add_aarch64_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE",
        "_ZN6driver29configure_aarch64_environmentER19PreprocessorOptions"),
    SRC / "driver/wasm_environment.cpp": (
        "_ZN6driver16add_wasm_headersER19PreprocessorOptionsRKSsS3_NS_16StandardIncludesE",
        "_ZN6driver26configure_wasm_environmentER19PreprocessorOptions"),
}


def prepare_directories(work, identity):
    for directory in ("system", "user"):
        (work / directory).mkdir()
    (work / "alias").symlink_to("system", target_is_directory=True)
    (work / "file").touch()
    if identity:
        os.link(work / "file", work / "hard")
        (work / "link").symlink_to("file")
        (work / "other").touch()
        (work / "dangling").symlink_to("absent")
        os.mkfifo(work / "fifo")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--suite", choices=SUITES)
    parser.add_argument("--runner", type=Path, help="Optional same-path container runner for the x86-64 CXC and target")
    parser.add_argument("--source-string", action="store_true", help="Overlay only the checkout's native_char_string.hpp")
    args = parser.parse_args()
    headers = {"cx/native_char_string.hpp": ROOT / "sdk/runtime/include/cx/native_char_string.hpp"}
    check = NativeCheck(args.compiler, args.directory, args.runner, headers if args.source_string else None)
    suites = [args.suite] if args.suite else SUITES
    if "target" in suites or "identity" in suites:
        prepare_directories(check.work, "identity" in suites)
    for suite in suites:
        objects = []
        for i, source in enumerate(SUITES[suite]):
            required = []
            if args.source_string and source.name != "fundamental_type.cpp":
                required.append(check.headers / "cx/native_char_string.hpp")
            if source.name in ("aarch64_environment.cpp", "wasm_environment.cpp", "host_environment.cpp"):
                required.append(SRC / "driver/builtin_template_declarations.h")
            if source.name in ("host_environment.cpp", "path_identity.cpp"):
                required.append(SRC / "support/path_identity.h")
                required.append(check.sysroot / "usr/lib/cxc/freestanding-fs-paths/include/cx/filesystem_path_native.hpp")
            objects.append(check.compile_source(source, f"{suite}-{i}-{source.stem}", required, ROLES.get(source, ())))
        check.link_and_run(suite, objects)
        if suite == "identity":
            file = (check.work / "file").stat()
            directory = (check.work / "system").stat()
            check.run("identity-stat", [check.work / "identity.app", file.st_dev, file.st_ino,
                                       directory.st_dev, directory.st_ino], expected=42)
            check.run("identity-wrong-stat", [check.work / "identity.app", file.st_dev, file.st_ino + 1,
                                             directory.st_dev, directory.st_ino], expected=9)


if __name__ == "__main__":
    main()
