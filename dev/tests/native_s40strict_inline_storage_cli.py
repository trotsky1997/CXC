#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile all observed inline storage demands before accepting absent code."""
from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_inline_storage

HEADER = "#include <cx/owned_char_storage.hpp>\n"
SIMPLE = """class Storage {
    char* p;
public:
    Storage() noexcept : p(nullptr) {}
    Storage(const Storage&) = delete;
    ~Storage() noexcept {}
    void clear() noexcept { p=nullptr; }
};
"""
RUNTIME = """int main(){
    cx::rt::owned_char_storage out(16);
    if(!cx::rt::try_encode_base64(out, "foo", 3))return 1;
    if(out.size()!=4 || out.data()[0]!='Z' || out.data()[1]!='m' ||
       out.data()[2]!='9' || out.data()[3]!='v' || out.data()[4])return 2;
    cx::rt::owned_char_storage other(cx::rt::move(out));
    if(!out.empty() || other.size()!=4 || other.data()[3]!='v')return 3;
    other.clear();
    return other.empty() && !other.data()[0] ? 42 : 4;
}
"""
FIELDS = ("inlineStorageFunctions", "inlineStorageAbsent", "inlineStorageClasses",
          "inlineStorageInstances", "inlineStorageCalls")


def mutations(s):
    for k in FIELDS:
        yield {key: val for key, val in s.items() if key != k}
        for value in (True, -1, 0.0, "1", None):
            yield {**s, k: value}
    for field, value in zip(FIELDS, (4097, 28, 27, 27, 1)):
        yield {**s, field: value}
    yield dict(s, inlineStorageUnknown=0)
    yield dict(s, emptyTranslationUnit=True)
    yield dict(s, inlineStorageCalls=1 << 20)
    yield dict(s, inlineStorageClasses=0)


def rejected():
    # main shares a demand epoch with a header helper that already calls
    # the same constructor. Deduplication must never hide the second use.
    for key, source in (
        ("construct", "int main(){cx::rt::owned_char_storage x(16);return 42;}"),
        ("global", "cx::rt::owned_char_storage x(16);" + MAIN),
        ("dormant-other", "inline void f(){cx::rt::owned_char_storage x(16);}" + MAIN),
        ("address", "int main(){auto p=&cx::rt::owned_char_storage::clear;return 42;}"),
        ("free-helper", "int main(){auto fn=&cx::rt::try_encode_base64;return 42;}"),
        ("encode", RUNTIME),
    ):
        yield key, HEADER + source
    yield "implicit-dtor", SIMPLE + "int main(){Storage x;return 42;}"
    yield "default", SIMPLE + "void f(Storage s = Storage());" + MAIN
    yield "escape", SIMPLE + "auto ptr=&Storage::clear;" + MAIN
    yield "unrelated", SIMPLE + "void f(Storage& s){s.clear();}" + MAIN
    yield "nested-address", SIMPLE.replace("p=nullptr;", "auto m=&Storage::clear;") + MAIN
    for key, old, new in (
        ("mutable", "char* p", "mutable char* p"),
        ("public", "char* p", "public: char* p"),
        ("static", "char* p", "static int count; char* p"),
        ("wrong-type", "char* p", "int* p"),
        ("volatile", "char* p", "volatile char* p"),
        ("final", "class Storage", "class Storage final"),
        ("virtual", "~Storage", "virtual ~Storage"),
        ("explicit-abi", "void clear", "[[noreturn]] void clear"),
        ("out-of-line", "void clear() noexcept { p=nullptr; }", "void clear() noexcept;"),
    ):
        yield key, SIMPLE.replace(old, new) + MAIN


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]
    control, baseline, _ = check.compile_source("control", MAIN)
    require(checked_inline_storage(baseline) and all(k not in baseline for k in FIELDS), "no owners")
    machine = Elf(control.read_bytes()).function("main", 1)
    for name, text, counts in (
        ("sdk", HEADER, (29, 29, 2, 2, 62)),
        ("local", SIMPLE, (3, 3, 1, 0, 0)),
        ("renamed", "namespace lib{" + SIMPLE.replace("Storage", "Buffer") + "}", (3, 3, 1, 0, 0)),
        ("internal", SIMPLE.replace("~Storage() noexcept {}", "~Storage() noexcept { clear(); }"),
         (3, 3, 1, 0, 1)),
    ):
        obj, s, _ = check.compile_source(name, text + MAIN)
        elf = Elf(obj.read_bytes())
        require(tuple(s[k] for k in FIELDS) == counts and checked_inline_storage(s)
                and s["functions"] == s["sourceFunctionsChecked"] == s["machineFunctions"] == 1
                and not s["runtimeCallChecks"] and exact_body(machine, elf.function("main", 1))
                and [r["symbol"] for r in elf.syms if r["symbol"]] == ["main"]
                and physical_elf(obj, s), name)
        if name == "sdk":
            require(not any(checked_inline_storage(row) for row in mutations(s)), "inconsistent proof")
        check.link_and_run(name, obj)

    negatives = list(rejected())
    for name, source in negatives:
        src = check.work / (name + ".cpp")
        src.write_text(source)
        obj = src.with_suffix(".ordinary.o")
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", obj], 0)
        if name == "encode":
            check.link_and_run(name, obj)
        check.compile_source(name, src, "")
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 1;}\n")
    check.compile_source("group", HEADER + MAIN, "outside", prior)
    print("Inline storage, 4 absent-code checks, ordinary storage execution,", len(negatives),
          "ordinary/Strict pairs, inconsistent evidence and group refusals PASS")


if __name__ == "__main__":
    main()
