#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise selected string and view predicates, assignment and overlapping appends."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--compiler", required=True, type=Path)
    ap.add_argument("--directory", required=True, type=Path)
    ap.add_argument("--runner", type=Path)
    ap.add_argument("--installed", action="store_true")
    args = ap.parse_args()
    names = {"native_char_string.hpp": "string", "native_string_view.hpp": "headers",
             "native_code_unit_string.hpp": "string", "native_char_traits.hpp": "headers"}
    headers = {"cx/" + name: ROOT / "sdk/runtime/include/cx" / name for name in names}
    fixture = ROOT / "dev/tests/fixtures/native_string_predicates/main.cpp"
    args.directory.mkdir(parents=True)
    for edition in (20, 23, 29):
        check = NativeCheck(args.compiler, args.directory / str(edition), args.runner,
                            None if args.installed else headers, edition=edition)
        required = []
        for name, component in names.items():
            folder = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
            path = (folder if args.installed else check.headers) / "cx" / name
            require(path.read_bytes() == headers["cx/" + name].read_bytes(), f"stale header {name}")
            required.append(path)
        obj = check.compile_source(fixture, required=required, flags=("-nostdinc", "-nostdinc++"))
        check.link_and_run("string-predicates", [obj])
        for extra in (fixture.with_name("numbers.cpp"),
                      fixture.parent.parent / "native_selected_char_string/code_units.cpp"):
            obj = check.compile_source(extra, required=required, flags=("-nostdinc", "-nostdinc++"))
            check.link_and_run(extra.stem + "-test", [obj])
        if edition == 20:
            source = check.work / "wrong-edition.cpp"
            source.write_text('#include <string>\nint main(){return std::string("x").contains("x");}\n')
            target = check.work / "wrong-edition.o"
            result = check.run("rejected", [*check.base, "-c", source, "-o", target], expected=1)
            require(not target.exists() and b"no member" in result.stderr and source.name.encode() in result.stderr,
                    f"unexpected C++20 result: {result.stderr}")


if __name__ == "__main__":
    main()
