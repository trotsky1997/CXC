#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Test Native any ownership, GPUI payload identity and model state transfers."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, reject_source, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true")
    args = parser.parse_args()
    sdk = ROOT / "sdk"
    inputs = {
        "headers": ("any", "cx/any.hpp"),
        "memory": ("new", "cx/unordered_map.hpp", "cx/unordered_table.hpp", "cx/linked_container.hpp"),
        "string": ("cx/native_char_string.hpp", "cx/decimal_representation.hpp", "cx/decimal_digits_core.hpp"),
    }
    originals = {}
    for component, names in inputs.items():
        for name in names:
            directory = (sdk / "runtime/include" if name.startswith("cx/") else
                         sdk / "native-minimal" / ("freestanding-" + component) / "include")
            originals[name] = directory / name
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else originals, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    paths = {}
    for component, names in inputs.items():
        directory = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        for name in names:
            path = (directory if args.installed else check.headers) / name
            require(path.read_bytes() == originals[name].read_bytes(), f"stale header {name}")
            paths[name] = path
    fixtures = ROOT / "dev/tests/fixtures/native_any"
    any_headers = [paths[name] for name in ("any", "cx/any.hpp", "new")]
    owned = check.compile_source(sdk / "tests/any_owned_unit.cpp", required=any_headers)
    check.link_and_run("owned", [owned], expected=0)
    for label, flags in (("rtti", ()), ("no-rtti", ("-fno-rtti",))):
        objects = [check.compile_source(fixtures / (name + ".cpp"), label + "-" + name,
                                        required=[*any_headers, fixtures / "payload.hpp"], flags=flags)
                   for name in ("provider", "consumer")]
        check.link_and_run(label, objects)
    mismatch = check.compile_source(fixtures / "mismatch.cpp", required=any_headers, flags=("-fno-exceptions",))
    check.link_and_run("terminate", [mismatch], expected=134)
    transfer = check.compile_source(fixtures / "transfer.cpp",
                                    required=[paths[name] for name in inputs["memory"][1:] + inputs["string"]])
    check.link_and_run("state-transfer", [transfer])
    reject_source(check, "not-copyable", """
#include <any>
struct OnlyMove { OnlyMove() = default; OnlyMove(const OnlyMove&) = delete; };
int main() { std::any value(std::in_place_type<OnlyMove>); }
""", "semantic", "no viable function")
    reject_source(check, "unsupported-aligned-new", """
#include <any>
struct alignas(128) OverAligned { int value; };
int main() { return (new OverAligned{42})->value; }
""", "semantic", "use of a deleted function")


if __name__ == "__main__":
    main()
