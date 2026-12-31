#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check a dormant code-unit fold and its closed specialization edge."""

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
CORE = "text_hash_core.hpp"
TEXT = f"#include <cx/{CORE}>\n"
EXTRA = "#include <cx/floating_hash_core.hpp>\n#include <cx/functional_core.hpp>\n"
BODY = (DIR / CORE).read_text().replace("#pragma once", "")
FIELDS = {"dormantTextFoldFunctions": 2, "dormantTextFoldEdges": 1, "dormantTextFoldAbsent": 2}


def positives():
    yield "direct", TEXT
    yield "after", EXTRA + TEXT
    yield "before", TEXT + EXTRA + TEXT
    names = {"text_key_fold": "weighted", "char_text_hash": "ascii", "CodeUnit": "Unit",
             "Unsigned": "Positive", "text": "p", "count": "n", "result": "acc",
             "i": "cursor", "cx": "math", "rt": "internal"}
    yield "renamed", re.sub(r"\b\w+\b", lambda m: names.get(m[0], m[0]), BODY)
    yield "largest-factor", BODY.replace("* 131", "* 2147483647")


def negatives():
    for name, old, new in (
            ("primary-constexpr", "constexpr ", ""),
            ("constraint", "class Unsigned>", "class Unsigned> requires (sizeof(Unsigned)>0)"),
            ("default", "class Unsigned>", "class Unsigned=unsigned char>"),
            ("nonnull", "const CodeUnit*", "const CodeUnit* const"),
            ("return-type", "constexpr std::size_t", "constexpr long"),
            ("actual-width", "std::size_t count", "unsigned int count"),
            ("local-sign", "std::size_t result", "long result"),
            ("seed", "result = 0", "result = 1"),
            ("index", "std::size_t i", "int i"),
            ("start", "i = 0", "i = count"),
            ("past-end", "i < count", "i <= count"),
            ("reverse", "i < count", "i > count"),
            ("wrong-limit", "i < count", "i < result"),
            ("step", "++i", "--i"),
            ("step-effect", "++i", "++count"),
            ("side-effect", "++i", "++i,++result"),
            ("write", "result = result", "count = result"),
            ("read", "result * 131", "count * 131"),
            ("operator", "result * 131", "result / 131"),
            ("different-sum", "131 +", "131 -"),
            ("large-factor", "131", "2147483648"),
            ("zero-factor", "131", "0"),
            ("variable-factor", "131", "count"),
            ("cast", "static_cast<Unsigned>", "static_cast<CodeUnit>"),
            ("element", "text[i]", "text[count]"),
            ("negative-index", "text[i]", "text[-i]"),
            ("deref", "text[i]", "*text"),
            ("twice", "text[i]", "text[i] + text[i]"),
            ("tail", "return result", "return count"),
            ("unreachable", "return result;", "return result; ++count;"),
            ("missing-noexcept", "count) noexcept", "count)"),
            ("wrapper-noexcept", "count) noexcept {\n    return cx", "count) {\n    return cx"),
            ("wrapper-result", "return cx::", "return 1+cx::"),
            ("text-arg", ">(text,count)", ">(nullptr,count)"),
            ("count-arg", ">(text,count)", ">(text,0)"),
            ("unsigned-arg", ",unsigned char>", ",int>"),
            ("argument-width", ",unsigned char>", ",unsigned long>"),
            ("unqualified", "return cx::rt::", "return ")):
        require(old in BODY, name)
        yield name, BODY.replace(old, new, 1) + MAIN
    yield "no-wrapper", BODY[:BODY.index("constexpr std::size_t char_text_hash")] + "}\n" + MAIN
    for name, code in (
            ("instantiation", "template std::size_t cx::rt::text_key_fold<char,unsigned char>"
                              "(const char*,std::size_t) noexcept;"),
            ("request", "auto p=&cx::rt::text_key_fold<char,unsigned char>;"),
            ("other-key", "auto p=&cx::rt::text_key_fold<int,unsigned>;"),
            ("wrapper-address", "auto p=&cx::rt::char_text_hash;"),
            ("runtime", 'int f(){return cx::rt::char_text_hash("a",1);}'),
            ("constant", 'constexpr auto n=cx::rt::char_text_hash("a",1);'),
            ("direct-call", "int f(){return cx::rt::text_key_fold<char,unsigned char>(nullptr,1);}"),
            ("additional-edge", "constexpr std::size_t more(const char* t,std::size_t n) noexcept {"
                                "return cx::rt::text_key_fold<char,unsigned char>(t,n);}"),
            ("extra-key-in-type", "using U=decltype(cx::rt::text_key_fold<int,unsigned>(nullptr,0));"),
            ("unrelated", "void f(){throw 1;}")):
        yield name, TEXT + code + "\n" + MAIN


def run(c):
    for name, prefix in positives():
        src = c.work / (name + ".cpp")
        src.write_text(prefix + MAIN)
        ordinary = c.compile_source(src, name + "-ordinary", course_object=True)
        obj, report, deps, diagnostics = [src.with_suffix(ext) for ext in (
            ".obj", ".safety.jsonl", ".deps.json", ".diag.json")]
        c.run(name, [*c.base, "--strict", f"--safety-report={report}", f"--dependency-facts={deps}",
                     f"--diagnostic-facts={diagnostics}", "-c", src, "-o", obj])
        if TEXT in prefix:
            for facts in (deps, c.work / (name + "-ordinary.deps.json")):
                header_identity(c, facts, CORE)
        policy, s = sdk.strict_safety(report)
        rest = (sdk.strict_json(diagnostics), sdk.strict_json(deps), str(src), obj)
        require(sdk.checked_evidence(policy, s, *rest) and all(s[k] == n for k, n in FIELDS.items()) and
                s["sourceFunctionsChecked"] == s["machineFunctions"] == 1 and
                not s["templateCallChecks"] and not s["objectCallChecks"] and
                exact_body(only_main(ordinary), only_main(obj)), name)
        for k, n in FIELDS.items():
            invalid = s.copy()
            del invalid[k]
            require(not sdk.checked_evidence(policy, invalid, *rest), (name, k))
            for v in (n+1, n-1, -1, True, float(n), str(n)):
                require(not sdk.checked_evidence(policy, {**s, k: v}, *rest), (name, k, v))
        for change in (dict.fromkeys(FIELDS, 0), {"dormantTextFoldOther": 1}):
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
    print(f"Strict text fold, {len(list(positives()))} pairs and {len(list(negatives()))} refusals")


if __name__ == "__main__":
    main()
