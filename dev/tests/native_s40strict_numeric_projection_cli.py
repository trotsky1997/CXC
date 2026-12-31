#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Canonical own-arguments do not select a wrapper or hide a numeric class use."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, require
from native_s40strict_numeric_cli import FAMILY, MAIN, SDK, run as inspect


FIRST = "template<class T> using Info=std::numeric_limits<T>;\n"
SECOND = "namespace ns {template<class U> using More=std::numeric_limits<U>;}\n"
OTHER = "namespace n {template<class U> using Same=Rank<U>;}\n"


def run(c):
    positives = [
        ("project", SDK + FIRST + MAIN, 42, 0),
        ("hit", SDK + FIRST + SECOND + "int main(){return std::numeric_limits<int>::digits;}", 31, 0),
        ("method", SDK + FIRST + "int main(){return std::numeric_limits<int>::lowest();}", 0, 2),
        ("comparison", SDK + "#include <utility>\n" + SECOND + MAIN, 42, 0),
        ("renamed", FAMILY + OTHER + "int main(){return n::Rank<int>::other();}", 42, 2),
    ]
    for label, text, code, calls in positives:
        path = c.work / f"{label}.cpp"
        path.write_text(text)
        ordinary = c.compile_source(path, label + "-ordinary", course_object=True)
        c.link_and_run(label + "-ordinary-run", [ordinary], expected=code)
        inspect(c, label, text, code, calls)
    extra = "template<class U> int take(std::numeric_limits<U>*);\n"
    for label, body in (
        ("raw", SDK + extra),
        ("prior", SDK + extra + FIRST),
        ("duplicate", SDK + FIRST + SECOND + extra),
        ("storage", SDK + FIRST + "const int* p=&std::numeric_limits<int>::digits;\n"),
        ("use", SDK + FIRST + "int via(){return Info<int>::digits;}\n"),
        ("empty-demand", SDK + FIRST + "int take(Info<int>*);\n"),
        ("cv", SDK + FIRST.replace("<T>", "<const T>")),
        ("pointer", SDK + FIRST.replace("<T>", "<T*>")),
        ("default", SDK + FIRST.replace("class T", "class T=int")),
        ("unverified", FAMILY.replace("return bound();", "return bound()+1;") + OTHER),
        ("member", FAMILY.replace("public:", "public: int a;") + OTHER),
        ("lexical", SDK + "namespace std{inline namespace extra{}}\n" + FIRST),
    ):
        inspect(c, label, body + MAIN)
        if label in ("raw", "duplicate"):
            # Independent demands are still refused. They must not take
            # ownership away from the 15 complete explicit definitions.
            rows = [json.loads(line) for line in (c.work / (label + ".jsonl")).read_text().splitlines()]
            require(rows[-1]["numericTraitClasses"] == 15 and not any(
                Path(r.get("file", "")).name == "native_numeric_limits.hpp" for r in rows), label)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", required=True, type=Path)
    p.add_argument("--directory", required=True, type=Path)
    p.add_argument("--runner", type=Path)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    run(c)
    print("Strict arithmetic projection identities, 5 pairs and 12 refusals passed")


if __name__ == "__main__":
    main()
