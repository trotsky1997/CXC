#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Bind a single defaulted exception construction to an unobserved inline throw."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf
from native_s40_strict_check import StrictCheck
from native_s40strict_decimal_rounding_cli import reject
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_throw_declarations, checked_shared_declarations


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base.append("-ffreestanding")
        for part in ("memory", "headers", "functional", "string"):
            check.base += ["-I", ROOT / f"sdk/native-minimal/freestanding-{part}/include"]
    base = "#include <cx/native_allocator.hpp>\n"
    root = "[[noreturn]] inline void fail() { throw std::bad_alloc(); }\n"
    helper = "namespace cx::rt {\n" + root + "}\n"
    ordinary = base + helper
    cases = (("no-use", base), ("single", ordinary), ("rename", ordinary.replace("fail", "stop")),
             ("diagnostic", ordinary.replace("[[noreturn]]", "[[noreturn,maybe_unused]]")),
             ("late", ordinary + "namespace {}\n"))
    for name, source in cases:
        obj, s, _ = check.compile_source(name, source + MAIN)
        require(checked_throw_declarations(s) and checked_shared_declarations(s), name)
        require(s["dormantThrowHelpers"] == int(name != "no-use") and
                s["functions"] == s["machineFunctions"] == 1 and s["runtimeCallChecks"] == 0
                and [x["symbol"] for x in Elf(obj.read_bytes()).syms if x["symbol"]] == ["main"]
                and physical_elf(obj, s), name)
        for k in ("dormantThrowHelpers", "dormantThrowConstructors", "dormantThrowAbsent"):
            require(not checked_throw_declarations({a: v for a, v in s.items() if a != k}), k)
            for bad in (-1, True, "1", s[k] + 1):
                require(not checked_throw_declarations({**s, k: bad}), k)
        require(not checked_throw_declarations(dict(s, dormantThrowExtra=0)), name)
        check.link_and_run(name, obj)
    changes = (
        ("bad_alloc()", "bad_alloc{}"), ("bad_alloc", "bad_array_new_length"),
        ("bad_alloc", "exception"), ("bad_alloc", "bad_function_call"),
        ("std::bad_alloc()", "1"), ("std::bad_alloc()", "::std::bad_alloc()"),
        ("throw ", "int n=0;throw "), ("inline void", "void"),
        ("inline void", "static inline void"), ("fail()", "fail(int=0)"),
        ("[[noreturn]]", "[[noreturn]] __attribute__((weak))"),
        ("throw std::bad_alloc();", "__builtin_trap();"),
    )
    for i, (before, after) in enumerate(changes):
        require(before in helper, before)
        reject(check, f"edit-{i}", base + helper.replace(before, after) + MAIN)
    incoming = ("inline void other(){throw std::bad_alloc();}", helper.replace("fail", "more"),
                "inline void call(){cx::rt::fail();}", "auto p=&cx::rt::fail;",
                "inline void consume(){std::bad_alloc value;}", "inline void more(){throw std::exception();}",
                "inline void another(){std::bad_alloc value;value.what();}")
    for i, suffix in enumerate(incoming):
        reject(check, f"extra-{i}", ordinary + suffix + MAIN)
    reject(check, "direct", ordinary + "int main(){cx::rt::fail();}")
    reject(check, "throw", ordinary + "int main(){throw std::bad_alloc();}")
    print(len(cases), "throw layouts,", len(changes) + len(incoming) + 2, "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
