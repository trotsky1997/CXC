#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check aggregate eligibility of user-declared constructors across the C++20 boundary."""
import json
from pathlib import Path

from native_s40_check import require
from native_s40_strict_check import StrictCheck


TYPES = """
struct Deleted { Deleted() = delete; };
struct Defaulted { Defaulted() = default; int value; };
struct Copy { Copy(const Copy&) = delete; int value; };
struct Move { Move(Move&&) = default; int value; };
struct Plain { int value; };
struct Explicit { explicit Explicit() = default; };
struct User { User() {} };
template<class T> struct Box { Box() = delete; T value; };
static_assert(__is_aggregate(Plain), "plain");
static_assert(!__is_aggregate(Explicit), "explicit constructor");
static_assert(!__is_aggregate(User), "user-provided constructor");
"""
EARLIER = """
static_assert(__is_aggregate(Deleted), "deleted");
static_assert(__is_aggregate(Defaulted), "defaulted");
static_assert(__is_aggregate(Copy), "copy");
static_assert(__is_aggregate(Move), "move");
static_assert(__is_aggregate(Box<int>), "class template");
int main() { Deleted empty{}; Defaulted d{21}; Box<int> b{21}; return d.value+b.value; }
"""
CURRENT = """
static_assert(!__is_aggregate(Deleted), "deleted");
static_assert(!__is_aggregate(Defaulted), "defaulted");
static_assert(!__is_aggregate(Copy), "copy");
static_assert(!__is_aggregate(Move), "move");
static_assert(!__is_aggregate(Box<int>), "class template");
static_assert(__is_trivially_constructible(Defaulted), "trivial");
int main() { Defaulted d{}; Plain p{42}; return p.value+d.value; }
"""
SDK = """#include <cx/utility_core.hpp>
struct Missing { Missing() = delete; };
struct Direct { explicit Direct() {} };
static_assert(cx::rt::pair_detail::implicit_default<int>);
static_assert(!cx::rt::pair_detail::implicit_default<Missing>);
static_assert(!cx::rt::pair_detail::implicit_default<Direct>);
int main() { cx::rt::pair<int,int> p = {}; return !p.first && !p.second ? 42 : 1; }
"""


def main():
    check = StrictCheck(__doc__)

    def compile_case(name, edition, source, refusal=None, required=()):
        base = [f"-std=c++{edition}" if x == "-std=c++29" else x for x in check.base]
        src = check.work / f"{name}.cpp"
        obj = check.work / f"{name}.o"
        facts = check.work / f"{name}.deps.json"
        src.write_text(source)
        check.run(name, [*base, f"--dependency-facts={facts}", "-c", src, "-o", obj], int(refusal is not None))
        if refusal is not None:
            diagnostics = json.loads((check.work / f"{name}.json").read_text())["stderr"]
            require(not obj.exists() and refusal in diagnostics, f"{name} missing constructor diagnostic")
            return
        deps = json.loads(facts.read_text())
        inputs = {Path(i["path"]).resolve() for i in deps["inputs"]}
        require(deps["accepted"] and deps["complete"] and deps["safety"] == "ordinary-native"
                and deps["cxxEdition"] == edition and deps["target"] == "linux-x64"
                and deps["objectBytes"] == obj.stat().st_size and deps["source"] == str(src)
                and deps["object"] == str(obj) and {src, *required} <= inputs, name)
        if check.sysroot:
            require(all(p == src or p.is_relative_to(check.sysroot) for p in inputs), "SDK header override")
        return obj

    for edition in (11, 14, 17, 20, 23, 29):
        name = f"edition{edition}"
        obj = compile_case(name, edition, TYPES + (EARLIER if edition < 20 else CURRENT))
        if edition in (17, 29):
            check.link_and_run(name, obj)

    for edition in (20, 29):
        for name, statement, message in (
            ("direct", "Deleted d{};", "use of a deleted function"),
            ("copy", "Deleted d={};", "use of a deleted function"),
            ("box", "Box<int> d{};", "use of a deleted function"),
            ("member", "Defaulted d{42};", "no viable function for the call"),
        ):
            compile_case(f"{name}{edition}", edition, TYPES + "int main(){" + statement + "return 42;}\n", message)

    sdk = compile_case("sdk", 29, SDK, required=(check.headers / "cx/utility_core.hpp",))
    check.link_and_run("sdk", sdk)
    print("Declared constructors: 6 editions, 8 expected refusals, 3 Linux x86-64 targets returned 42")


if __name__ == "__main__":
    main()
