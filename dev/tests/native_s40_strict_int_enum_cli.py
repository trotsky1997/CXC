#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove fixed-int declarations with the actual errno header and Linux x64 code generation."""
from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck


def main():
    check = StrictCheck(__doc__)
    positives = (
        ("errno", '#include <cx/errno.hpp>\nint main(){return 42;}', (1, 43, 0, 0, 0, 0, 0)),
        ("boundary", "namespace n { enum Limit:int { Zero=0, Max=2147483647 }; } "
                     "enum Sparse:int { A=1, B=125 }; int main(){return 42;}", (2, 4, 0, 0, 0, 0, 0)),
        ("source-language", ROOT / "dev/tests/fixtures/native_source_language_enum/main.cpp", (2, 8, 1, 1, 2, 1, 1)),
    )
    counters = ("enumDeclarationChecks", "enumEnumeratorChecks", "enumParameterChecks",
                "enumAbiParameterChecks", "enumArgumentChecks", "enumComparisonChecks", "enumLowirComparisons")
    for name, source, expected in positives:
        required = (check.errno,) if name == "errno" else ()
        project = ((ROOT / "dev/src/support/source_language_is_c.h", ROOT / "dev/src/lex/source_language.h")
                   if name == "source-language" else ())
        obj, summary, _ = check.compile_source(name, source, required=required, project_headers=project)
        require(tuple(summary[k] for k in counters) == expected, f"wrong enum facts for {name}")
        check.link_and_run(name, obj)
        print(name, expected, "target 42", flush=True)

    refusals = {
        "implicit": "enum E:int { A=1, B };",
        "negative": "enum E:int { A=-1 };",
        "expression": "enum E:int { A=1+1 };",
        "unsigned": "enum E:unsigned int { A=1 };",
        "wider": "enum E:long { A=1 };",
        "scoped": "enum class E:int { A=1 };",
        "attribute": "enum __attribute__((packed)) E:int { A=1 };",
        "runtime": "enum E:int { A=1 }; int read(){return A;}",
        "parameter": "enum E:int { A=1 }; bool f(E e){return e==A;}",
        "large": "enum E:int {" + ",".join(f"A{i}={i}" for i in range(257)) + "};",
    }
    for name, text in refusals.items():
        check.compile_source(name, text + " int main(){return 42;}", refusal="")
    print(len(refusals), "Strict refusals")


if __name__ == "__main__":
    main()
