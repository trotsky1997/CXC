#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""C++26 type reflection, including the exact CX feature probe, without full reflection claims."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require, reject_source

SOURCE = ROOT / "dev/tests/fixtures/native_type_reflection/main.cpp"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=False)
    for edition in (23, 26, 29):
        check = NativeCheck(args.compiler, args.directory / str(edition), args.runner, edition=edition)
        check.base.extend(("-nostdinc", "-nostdinc++"))
        if edition < 26:
            reject_source(check, "edition", "auto r=^^int;", "parse", "syntax error")
            continue
        header = check.sysroot / "usr/lib/cxc/freestanding-headers/include/meta"
        require(header.read_bytes() == (ROOT / "sdk/native-minimal/freestanding-headers/include/meta").read_bytes(),
                "installed <meta> does not match the selected source")
        example = check.work / "catalog.cpp"
        example.write_text("#include <meta>\nstatic_assert(std::meta::is_type(^^int));int main(){}\n")
        obj = check.compile_source(example, required=[header], flags=["-freflection"])
        check.link_and_run("catalog", [obj], expected=0)
        types = check.compile_source(SOURCE, required=[header])
        check.link_and_run("types", [types])
        for label, content in {
            "spaced": "^ ^int", "alternative": "xor xor int", "value": "^^42",
            "expression": "^^(n)", "unknown": "^^Missing", "variable": "^^n",
        }.items():
            reject_source(check, label, "#include <meta>\nint n;constexpr auto r=" + content + ";", "parse", "syntax error")
        alias = "reflection of a type alias is not supported"
        for label, content, message in (
            ("alias", "using I=int;constexpr auto v=^^I;", alias),
            ("typedef", "struct S{};typedef S T;constexpr auto v=^^T;", alias),
            ("template_alias", "template<class T>using P=T*;constexpr auto r=^^P<int>;", alias),
            ("placeholder", "constexpr auto r=^^auto;", "auto in a type-id"),
            ("unequal", "static_assert(^^int == ^^const int);", "static assertion failed"),
            ("untyped", "static_assert(std::meta::is_type(42));", "no viable function"),
            ("runtime", "bool f(std::meta::info r){return std::meta::is_type(r);}", "immediate invocation"),
        ):
            reject_source(check, label, "#include <meta>\n" + content, "semantic", message)


if __name__ == "__main__":
    main()
