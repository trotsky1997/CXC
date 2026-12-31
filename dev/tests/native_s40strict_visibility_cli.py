#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Distinguish later inline nominations from visible or unresolved uses."""

import argparse
from pathlib import Path

from native_s40_check import NativeCheck
from native_s40strict_common_pair_cli import PAIR
from native_s40strict_invocation_cli import MAIN, PATTERN, PUBLIC, compile_probe


def run(check):
    later = "namespace std {inline namespace later {}}\n"
    # Declaration order crosses includes, presumed locations and multiple
    # namespace openings. A later nomination cannot affect an earlier probe.
    compile_probe(check, "late", PUBLIC + later + MAIN, False)
    compile_probe(check, "mapped", PUBLIC + '#line 1 "before.hpp"\n' + later +
                  "namespace std {inline namespace last {}}\n" + MAIN, False)
    project = "namespace project {inline namespace local {}}\n"
    for label, family in (("integral", PAIR), ("invocation", PATTERN)):
        compile_probe(check, label + "-late", PUBLIC + family + project + MAIN, False)
        compile_probe(check, label + "-early", project + family + MAIN, True)
    rejected = {
        "early": later + PUBLIC + MAIN,
        "mixed": later + PUBLIC + "namespace std {inline namespace newer {}}\n" + MAIN,
        "mapped-early": '#line 9876 "after.hpp"\n' + later + PUBLIC + MAIN,
        "directive": PUBLIC + "namespace std {namespace late {} using namespace late;}\n" + MAIN,
        "instantiated": PUBLIC + later + "template struct std::is_invocable<int>;\n" + MAIN,
        "pair-instantiated": PUBLIC + later + "using key=std::common_type<int,long>::type;\n" + MAIN,
        "swapped": PUBLIC + PAIR.replace("number<B>::value", "number<A>::value") + project + MAIN,
        "rewired": PUBLIC + PATTERN.replace("using type=decltype", "using other=decltype") + project + MAIN,
    }
    for label, source in rejected.items():
        compile_probe(check, label, source, True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print("Strict type trait definition-point visibility PASS")


if __name__ == "__main__":
    main()
