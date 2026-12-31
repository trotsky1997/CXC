#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check constructor cleanup at shared and independent returns with the selected Linux runtime."""
import argparse
from pathlib import Path
import re

from native_s40_check import NativeCheck, ROOT, reject_source, require


CASES = ROOT / "dev/tests/fixtures/native_constructor_shared_returns"


def terminal_check(check):
    # Inspect the same selected Native compilation as the object build.
    # The source itself has no headers and uses the plain lowering path.
    out = check.work / "returns.lowir"
    check.run("returns-ir", [*check.base, "-S", "-emit-lowir", CASES / "returns.cpp", "-o", out])
    ir = out.read_text()
    for name in ("Shared", "Plain", "Single"):
        match = re.search(rf"^function @{name}__{name}\(.*?^\}}", ir, re.S | re.M)
        require(match, f"no constructor body for {name}")
        body = match.group()
        terminal = re.findall(r"block \^return_cleanup_terminal_\d+:\s*(.*?return void)", body, re.S)
        if name == "Single":
            require(not terminal, "the independent early return must not share a terminal")
            continue
        require(body.count("jump ^return_cleanup_action_") >= 2, f"missing shared exits for {name}")
        expected = ["eh_end", "return", "void"] if name == "Shared" else ["return", "void"]
        require(len(terminal) == 1 and terminal[0].split() == expected, f"{name}: {terminal!r}")
        if name == "Shared":
            require("eh_cleanup ^constructor_cleanup_" in body and "block ^return_cleanup_exit_" in body,
                    "shared returns must cover a subobject and a local try")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    terminal_check(check)
    reject_source(check, "value", "struct N{N(bool b){if(b)return 1;return;}};", "semantic",
                  "return with a value in a function returning void")
    reject_source(check, "handler", "struct N{N(bool b)try {if(b)return;return;}catch(...){return;}};",
                  "semantic", "a return statement in a handler of a constructor")
    filesystem = check.sysroot / "usr/lib/cxc/freestanding-fs-paths/include/filesystem"
    for case in ("returns", "paths"):
        for level in (0, 2):
            name = f"{case}-O{level}"
            obj = check.compile_source(CASES / (case + ".cpp"), name, [filesystem] if case == "paths" else [],
                                       flags=[f"-O{level}"], course_object=level == 0)
            check.link_and_run(name, [obj])


if __name__ == "__main__":
    main()
