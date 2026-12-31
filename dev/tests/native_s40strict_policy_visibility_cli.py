#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Use the semantic declaration order for character and view lookups."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_extent_record_cli import MAIN, header_identity
from native_s40strict_span_cli import SYMBOL
from native_s40strict_span_inputs_cli import verify

SPAN = "#include <span>\n"
TEXT = "#include <string_view>\n"
UNIT = "#include <cx/native_char_traits.hpp>\n"
SEARCH = "#include <cstring>\n"
LATE = "namespace std {inline namespace later {}}\n"
REMAPPED = '#line 1 "early.hpp"\n' + LATE + "namespace std {inline namespace last {}}\n"


def positives():
    yield "search", SEARCH + LATE
    yield "specializations", UNIT + REMAPPED
    yield "view", TEXT + LATE
    yield "borrow", SPAN + TEXT + REMAPPED
    yield "reverse", TEXT + SPAN + LATE


def insert(path, point):
    text = (ROOT / path).read_text()
    require(text.count(point) == 1, point)
    return text.replace("#pragma once", "").replace(point, "inline namespace visible {}\n" + point)


def negatives():
    yield "explicit-directive", TEXT + "namespace x {} namespace std {using namespace x;}\n" + MAIN
    yield "early", LATE + TEXT + MAIN
    yield "both", '#line 96000 "later.hpp"\n' + LATE + SPAN + TEXT + REMAPPED + MAIN
    # The earlier owner alias may have already requested the narrow
    # specialization. Its cache binding cannot serve as the base lookup.
    yield "between", SPAN + LATE + TEXT + MAIN
    for unit in ("char", "wchar_t", "char16_t", "char32_t", "char8_t"):
        marker = f"template<> struct char_traits<{unit}>"
        yield "before-" + unit, SPAN + insert("sdk/runtime/include/cx/native_char_traits.hpp", marker) + MAIN
    yield "between-overloads", insert("sdk/native-minimal/include/cstring", "inline char* strchr(") + MAIN
    yield "before-final-wrapper", insert("sdk/native-minimal/include/cstring", "inline char* strstr(") + MAIN
    yield "shadow", TEXT + LATE + "auto p=&std::char_traits<char>::eq;\n" + MAIN
    yield "new-call", TEXT + LATE + 'const char* run() {return std::strstr("abc","a");}\n' + MAIN
    yield "observe", SPAN + TEXT + LATE + "auto p=&std::span<const char>::data;\n" + MAIN
    yield "extra-formation", TEXT + LATE + "int call(std::char_traits<char>*);\n" + MAIN
    yield "extra-search", SEARCH + LATE + "namespace std { int strchr(int); }\n" + MAIN
    yield "defect", TEXT + REMAPPED + "void fail(){throw 0;}\n" + MAIN


def run(check):
    for name, prefix in positives():
        verify(check, name, prefix + MAIN, [SYMBOL] if SPAN in prefix else [])
        for suffix in (".deps.json", "-ordinary.deps.json"):
            deps = check.work / (name + suffix)
            if TEXT in prefix or UNIT in prefix:
                header_identity(check, deps, "native_char_traits.hpp")
            if TEXT in prefix:
                header_identity(check, deps, "native_string_view.hpp")
            if SPAN in prefix:
                header_identity(check, deps, "native_span.hpp")
    for name, text in negatives():
        verify(check, name, text, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict character lookup points, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
