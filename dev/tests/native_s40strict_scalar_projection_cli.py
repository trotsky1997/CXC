#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Closed dormant scalar projections and a binary64 representation reader."""

import argparse
from pathlib import Path
import re
import sys

from native_s40_check import NativeCheck, ROOT, require
from native_s40strict_extent_record_cli import MAIN, header_identity, only_main
from native_s40strict_span_inputs_cli import verify, exact_body

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk

DIR = ROOT / "sdk/runtime/include/cx"
CORE = "scalar_hash_core.hpp"
FLOAT = "floating_hash_core.hpp"
SCALAR = f"#include <cx/{CORE}>\n"
BOTH = f"#include <cx/{FLOAT}>\n"


def body(header):
    text = (DIR / header).read_text()
    return text.replace("#pragma once", "").replace(f'#include "{CORE}"', "")


def positives():
    yield "scalar", SCALAR, 4
    yield "binary", BOTH, 5
    yield "twice", SCALAR + BOTH + SCALAR, 5
    names = {"scalar_hash": "Bits", "T": "Input", "value": "x", "bits": "word",
             "cx": "adapt", "rt": "detail"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: names.get(m[0], m[0]), body(CORE) + body(FLOAT)), 5


def negatives():
    core, extra = body(CORE), body(FLOAT)
    for name, text, old, new in (
            ("no-width", core, 'static_assert(sizeof(std::size_t) == 8,', 'static_assert(true,'),
            ("wrong-width", core, 'sizeof(std::size_t)', 'sizeof(std::int64_t)'),
            ("alter-order", core, 'value) const noexcept', 'value) const noexcept(true)'),
            ("remove-cv", core, 'value) const noexcept', 'value) noexcept'),
            ("no-constexpr", core, 'constexpr std::size_t', 'std::size_t'),
            ("missing-noexcept", core, 'value) const noexcept', 'value) const'),
            ("another-method", core, 'scalar_hash<bool> {', 'scalar_hash<bool> { int extra();'),
            ("stateful", core, 'scalar_hash<bool> {', 'scalar_hash<bool> { int field;'),
            ("wrong-argument", core, 'bool value', 'int value'),
            ("wrong-result", core, 'std::size_t operator', 'std::int64_t operator'),
            ("different-operand", core, '(value);', '(!value);'),
            ("different-cast", core, 'static_cast<std::size_t>(value)', 'std::size_t(value)'),
            ("side-effect", core, 'return static_cast', 'value = false; return static_cast'),
            ("wrong-sign", core, '>(value);', '> (-value);'),
            ("default", core, 'template<class T>', 'template<class T=bool>'),
            ("other-family", core, 'scalar_hash<bool>', 'scalar_hash<char>'),
            ("no-guard", core+extra, 'sizeof(double) == 8', 'true'),
            ("different-input", core+extra, 'double value', 'std::uint64_t value'),
            ("local-write", core+extra, 'const std::uint64_t bits', 'std::uint64_t bits'),
            ("local-type", core+extra, 'const std::uint64_t bits', 'const std::int64_t bits'),
            ("bit-result", core+extra, 'bit_cast(std::uint64_t,', 'bit_cast(std::int64_t,'),
            ("numeric-cast", core+extra, '__builtin_bit_cast(std::uint64_t,value)', 'static_cast<std::uint64_t>(value)'),
            ("negative-input", core+extra, 'std::uint64_t,value', 'std::uint64_t,-value'),
            ("wrong-mask", core+extra, '0x7fffffffffffffffUL', '0x7ffffffffffffffeUL'),
            ("signed-zero", core+extra, '& 0x7fffffffffffffffUL', '& 0xffffffffffffffffUL'),
            ("wrong-branch", core+extra, '== 0', '!= 0'),
            ("nonzero", core+extra, '? 0 :', '? 1 :'),
            ("alter-bits", core+extra, '(bits);', '(~bits);')):
        require(old in text, name)
        yield name, text.replace(old, new, 1) + MAIN
    yield "incomplete-family", core[:core.index("template<> struct scalar_hash<std::uint8_t>")] + "}\n" + MAIN
    yield "trailing-assert", core + extra[:extra.index("template<>")] + "}\n" + MAIN
    for name, code in (
            ("request", "using U=cx::rt::scalar_hash<bool>;"),
            ("unknown-key", "using U=cx::rt::scalar_hash<short>;"),
            ("request-double", "using U=cx::rt::scalar_hash<double>;"),
            ("instantiate", "int f(){cx::rt::scalar_hash<bool> h;return 1;}"),
            ("use", "int f(bool x){return cx::rt::scalar_hash<bool>{}(x);}"),
            ("use-double", "int f(double x){return cx::rt::scalar_hash<double>{}(x);}"),
            ("address", "auto p=&cx::rt::scalar_hash<bool>::operator();"),
            ("address-double", "auto p=&cx::rt::scalar_hash<double>::operator();"),
            ("other", "void f(){throw 7;}")):
        yield name, BOTH + code + "\n" + MAIN


def run(c):
    for name, prefix, expected in positives():
        src = c.work / (name + ".cpp")
        src.write_text(prefix + MAIN)
        ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
        obj, report, deps, diagnostics = [src.with_suffix(ext) for ext in (
            ".obj", ".safety.jsonl", ".deps.json", ".diag.json")]
        c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                     f"--diagnostic-facts={diagnostics}", "-c", src, "-o", obj])
        if name != "renamed":
            for facts in (deps, c.work / (name + "-ordinary.deps.json")):
                header_identity(c, facts, CORE)
                if expected == 5:
                    header_identity(c, facts, FLOAT)
        policy, s = sdk.strict_safety(report)
        rest = (sdk.strict_json(diagnostics), sdk.strict_json(deps), str(src), obj)
        fields = ("dormantScalarProjections", "dormantScalarAbsent")
        require(sdk.checked_evidence(policy, s, *rest) and all(s[k] == expected for k in fields) and
                s["sourceFunctionsChecked"] == s["machineFunctions"] == 1 and
                not s["templateCallChecks"] and not s["objectCallChecks"] and
                exact_body(only_main(ordinary), only_main(obj)), name)
        for k in fields:
            invalid = s.copy()
            del invalid[k]
            require(not sdk.checked_evidence(policy, invalid, *rest), (name, k))
            for v in (expected + 1, expected - 1, 0, True, float(expected), str(expected)):
                require(not sdk.checked_evidence(policy, {**s, k: v}, *rest), (name, k, v))
        for change in (dict.fromkeys(fields, 3), dict.fromkeys(fields, 6), {"dormantScalarOther": expected}):
            require(not sdk.checked_evidence(policy, {**s, **change}, *rest), name)
        c.link_and_run(name + "-ordinary-run", [ordinary])
        c.link_and_run(name + "-strict-run", [obj])
    for name, source in negatives():
        verify(c, name, source, None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    run(check)
    print(f"Strict scalar projections, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
