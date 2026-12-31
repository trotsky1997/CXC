#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check constructor demand at the boundary of constant and dynamic initialization."""
import json

from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN

DECL = """extern "C" int extra();
struct A {
    int value;
    constexpr explicit A(int x) : value(x ? x : extra()) {}
};
"""
CONST = "inline constexpr A val(42);\n"
USE = "int main(){return val.value;}"
LIVE = 'extern "C" int extra(){return 42;} int zero(){return 0;}\n'


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]

    def ordinary(key, code, flags=()):
        path = check.work / (key + ".cpp")
        path.write_text(code)
        obj = path.with_suffix(".o")
        check.run(key + "-compile", [*check.base, *flags, "-c", path, "-o", obj], 0)
        elf = Elf(obj.read_bytes())
        return obj, {r["symbol"]: r for r in elf.syms if r["symbol"]}

    for key, fragment, flags in (
        ("constant", CONST + USE, ()),
        ("local", "int main(){static constexpr A val(42);return val.value;}", ()),
        ("braces", "struct P{A a;A b;};inline constexpr P v{A(20),A(22)};"
                   "int main(){return v.a.value+v.b.value;}", ()),
        ("debug", CONST + USE, ("-g",)),
        ("optimized", CONST + USE, ("-O2",)),
    ):
        obj, symbols = ordinary(key, DECL + fragment, flags)
        require("extra" not in symbols and not any(n.startswith("_ZN1AC") for n in symbols), key)
        if key == "constant":
            require(symbols["val"]["binding"] == 2 and symbols["val"]["size"] == 4, key)
        check.link_and_run(key, obj)

    for key, decl, code in (
        ("dynamic", DECL, "A val(zero());" + USE),
        ("mixed", DECL, CONST + "int main(){A v(zero());return v.value;}"),
        ("forced", DECL.replace("constexpr explicit", "__attribute__((used)) constexpr explicit"), CONST + USE),
    ):
        obj, symbols = ordinary(key, decl + LIVE + code)
        require(all(symbols[n]["sectionIndex"] for n in ("_ZN1AC1Ei", "extra")), key)
        check.link_and_run(key, obj)

    # Both TUs retain the same COMDAT data. No constructor code or unused
    # provider is needed even when the object address escapes to the peer.
    a, left = ordinary("producer", DECL + CONST + 'extern "C" const A* ptr(){return &val;}')
    b, right = ordinary("consumer", DECL + CONST + 'extern "C" const A* ptr();'
                        'int main(){return ptr()==&val ? ptr()->value : 1;}')
    for syms in (left, right):
        require("extra" not in syms and syms["val"]["binding"] == 2 and syms["val"]["size"] == 4,
                "missing weak value")
    image = check.work / "cross"
    facts = check.work / "cross.link.json"
    check.run("cross-link", [*check.base, "--linker=cxclinker", "--link-facts", facts, a, b, "-o", image], 0)
    require(json.loads(facts.read_text())["proof"]["validatedImage"], "cross-TU image")
    check.run("cross-run", [*check.runner, image], 42)

    if check.sysroot:
        for name, keys in (
            ("compare", ["_ZNSt15strong_ordering" + str(len(s)) + s + "E"
                         for s in ("less", "equal", "equivalent", "greater")]),
            ("optional", ["_ZSt7nullopt", "_ZSt8in_place"]),
        ):
            obj, symbols = ordinary(name, "#include <" + name + ">\n" + MAIN)
            require(set(symbols) == {"main", *keys} and
                    all(symbols[n]["binding"] == 2 and symbols[n]["type"] == 1 and symbols[n]["size"] == 1
                        for n in keys), name)
            check.link_and_run(name, obj)
    print("Constant constructor roots, dynamic calls, retained data, cross-TU address identity PASS")


if __name__ == "__main__":
    main()
