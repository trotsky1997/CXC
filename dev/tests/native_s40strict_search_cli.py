#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove the closed byte searches stay dormant; reject any extra demand or changed cursor."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf

COUNTS = ("dormantSearchFunctions", "dormantSearchEdges", "dormantSearchNotLowered")
INCOMPLETE = "incomplete dormant byte-search"
DEMAND = "external demand on a dormant byte-search"


def check_image(check, name, source, machine, bridges=0, required=()):
    obj, summary, _ = check.compile_source(name, source, required=required)
    elf = Elf(obj.read_bytes())
    require(tuple(summary[k] for k in COUNTS) == (8, 5, 8)
            and summary["byteBridgeDeclarationChecks"] == bridges
            and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                              "machineFunctions", "abiFunctions"))
            and all(summary[k] == 0 for k in ("runtimeCallChecks", "constantCallChecks", "byteReadChecks",
                                              "byteWriteChecks", "bytePhysicalRegions"))
            and physical_elf(obj, summary) and exact_body(machine, elf.function("main", 1))
            and [s["symbol"] for s in elf.syms if s["symbol"]] == ["main"], name)
    check.link_and_run(name, obj)


def renamed(header):
    # Keep real types, overloads and bodies. Neither namespace, function,
    # local names nor the source path provide proof.
    start = header.index("inline const char* strchr(")
    tail = header.index("\n}", header.index("inline char* strstr("))
    text = "namespace app {\n" + header[start:tail] + "\n}\n}\n"
    return (text.replace("std::", "app::").replace("strchr", "first").replace("strrchr", "last")
            .replace("strpbrk", "any").replace("strstr", "find").replace("text", "source"))


def mutations():
    yield "early-stop", "if (!*source)", "if (*source)"
    yield "wrong-key", "(value);", "(*source);"
    yield "storage", "const unsigned char byte", "static const unsigned char byte"
    yield "late-inc", "++source;", "source++;"
    yield "no-stop", "return nullptr;", "return source;"
    yield "wrong-saved", "match=source;", "match=nullptr;"
    yield "wrong-last", "return match;", "return source;"
    yield "preincrement", "while (*source++);", "while (*++source);"
    yield "misdirected-any", "first(choices,*source)", "last(choices,*source)"
    yield "same-origin", "first(choices,*source)", "first(source,*source)"
    yield "wrong-return", "return source;\n    return nullptr;", "return choices;\n    return nullptr;"
    yield "skip-pattern", "if (!*pattern)", "if (!*source)"
    yield "cursor-alias", "cursor=source;", "cursor=pattern;"
    yield "part-alias", "part=pattern;", "part=source;"
    yield "cursor-guard", "while (*part &&", "while (*cursor &&"
    yield "short-circuit", "while (*part &&", "while (*part ||"
    yield "different-byte", "*cursor==*part", "*cursor!=*part"
    yield "double-increment", "++cursor; ++part;", "++cursor; ++cursor;"
    yield "missed-stop", "if (!*part)", "if (!*cursor)"
    yield "extra-load", "++cursor;", "*cursor; ++cursor;"
    yield "extra-write", "return const_cast", "*source = 0; return const_cast"
    yield "wrong-overload", "app::last(static_cast", "app::first(static_cast"
    yield "wrong-cv-origin", "app::find(static_cast<const char*>(source),pattern)", "app::find(pattern,source)"
    yield "wrong-delegate", ">(source),value", ">(source),*source"
    yield "extra-cast", "static_cast<const char*>(source)", "reinterpret_cast<const char*>(source)"
    yield "not-inline", "inline const char* first", "const char* first"
    yield "default-key", "int value) noexcept", "int value = 7) noexcept"
    yield "noexcept-operand", "noexcept {", "noexcept(true) {"
    yield "redundant-no-op", "++source;", "++source; ;"


def demands():
    # The first two cases land on a deduplicated root with call already true.
    yield "extra-root", 'int main(){return app::first("x",120) ? 42 : 0;}'
    yield "address", 'int main(){auto p=static_cast<const char*(*)(const char*,int) noexcept>(&app::first);return 42;}'
    yield "mutable", 'int main(){char a[2]="a";return app::first(a,97) ? 42 : 0;}'
    yield "extra-inline", 'inline bool use(){return app::any("a","b")!=nullptr;}' + MAIN
    yield "saturate", 'int global = (' + 'app::first("x",120),' * 256 + '42);' + MAIN


def main():
    check = StrictCheck(__doc__)
    if check.sysroot is None:
        check.base += ["-ffreestanding"]
    headers = check.sysroot / "usr/include" if check.sysroot else ROOT / "sdk/native-minimal/include"
    header = headers / "cstring"
    control, summary, _ = check.compile_source("control", MAIN)
    require(not any(summary[k] for k in COUNTS), "cold counters")
    machine = Elf(control.read_bytes()).function("main", 1)
    check_image(check, "cstring", "#include <cstring>" + MAIN, machine, 2, [header, headers / "string.h"])
    family = renamed(header.read_text())
    check_image(check, "renamed", family + MAIN, machine)

    def reject(label, source, expected):
        src = check.work / (label + ".cpp")
        src.write_text(source)
        check.run(label + "-ordinary", [*check.base, "-c", src, "-o", check.work / (label + ".control.o")], 0)
        _, summary, _ = check.compile_source(label, src, expected)
        require(summary["dormantSearchNotLowered"] == 0, label)

    for name, before, after in mutations():
        require(before in family, name)
        reject(name, family.replace(before, after, 1) + MAIN, INCOMPLETE)
    for name, run in demands():
        reject(name, family + run, DEMAND)
    prior = check.work / "prior.cpp"
    prior.write_text("int prior(){return 0;}\n")
    check.compile_source("grouped", family + MAIN, "function result/arity", prior)
    print("Checked <cstring> and renamed family, 8 unlowered identities and 5 internal calls,",
          len(list(mutations())), "mutations,", len(list(demands())), "extra demands, grouped refusal")


if __name__ == "__main__":
    main()
