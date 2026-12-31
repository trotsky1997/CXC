#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run pointer range, signed comparison, type trait and ownership controls."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true", help="verify the installed headers against the checkout")
    args = parser.parse_args()
    root = ROOT / "sdk/native-minimal/freestanding-headers/include"
    headers = {name: root / name for name in ("ranges", "utility", "type_traits")}
    headers["cstddef"] = ROOT / "sdk/native-minimal/include/cstddef"
    headers["cx/native_concepts.hpp"] = ROOT / "sdk/runtime/include/cx/native_concepts.hpp"
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else headers, edition=29)
    selected = check.sysroot / "usr/lib/cxc/freestanding-headers/include" if args.installed else check.headers
    required = {}
    for name, original in headers.items():
        header = selected / name
        if args.installed and name == "cstddef":
            header = check.sysroot / "usr/include/cstddef"
        require(header.read_bytes() == original.read_bytes(), f"stale header {header}")
        required[name] = header
    fixture = ROOT / "dev/tests/fixtures/native_pointer_ranges/main.cpp"
    for name, files in (("main", ("ranges", "utility", "type_traits", "cstddef")),
                        ("byte", ("cstddef", "cx/native_concepts.hpp"))):
        obj = check.compile_source(fixture.with_name(name + ".cpp"), required=[required[k] for k in files],
                                   flags=("-nostdinc", "-nostdinc++"))
        check.link_and_run("pointer-ranges-" + name, [obj])
    for name, expression in (("temporary", "*std::ranges::begin(std::vector<int>{4,5})"),
                             ("dangling", "*std::ranges::data(std::array<int,2>{4,5})"),
                             ("boolean", "std::cmp_less(true,42)")):
        source = check.headers / (name + ".cpp")
        source.parent.mkdir(exist_ok=True)
        source.write_text('#include <ranges>\n#include <vector>\n#include <array>\n#include <utility>\n'
                          'int main() { return ' + expression + '; }\n')
        target = check.work / (name + ".o")
        result = check.run(name, [*check.base, "-nostdinc", "-nostdinc++", "-c", source, "-o", target], expected=1)
        require(not target.exists() and b"no viable function" in result.stderr and source.name.encode() in result.stderr,
                f"unexpected negative control {name}: {result.stderr}")
    print("Selected Native pointer ranges and integer comparisons PASS")


if __name__ == "__main__":
    main()
