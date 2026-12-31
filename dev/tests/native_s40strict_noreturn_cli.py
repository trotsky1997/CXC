#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Prove a bare [[noreturn]] declaration contributes no runtime edge or symbol."""
from native_s40_check import require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf
from native_self_bootstrap import checked_unused_terminators, checked_view_methods

C = 'extern "C" [[noreturn]] void abort() noexcept;\nnamespace std { using ::abort; }\n'
CPP = "namespace cx::rt::native_exception_detail { [[noreturn]] void throw_view_substr_out_of_range(); }\n"
LOCAL = "[[noreturn]] void stop();\n"
FIELDS = ("unusedNoreturnDeclarations", "unusedNoreturnAbsent")


def main():
    check = StrictCheck(__doc__)
    if not check.sysroot:
        check.base += ["-ffreestanding"]
    control, baseline, _ = check.compile_source("control", MAIN)
    expected = Elf(control.read_bytes()).function("main", 1)
    require(checked_unused_terminators(baseline) and all(k not in baseline for k in FIELDS), "control")
    for name, text, count in (("decl", LOCAL, 1), ("freestanding", C, 1),
                              ("exception", CPP, 1), ("both", C + CPP, 2)):
        obj, summary, _ = check.compile_source(name, text + MAIN)
        elf = Elf(obj.read_bytes())
        require(checked_unused_terminators(summary) and all(summary[k] == count for k in FIELDS)
                and summary["functions"] == summary["machineFunctions"] == summary["sourceFunctionsChecked"] == 1
                and not summary["runtimeCallChecks"] and physical_elf(obj, summary)
                and exact_body(expected, elf.function("main", 1))
                and [r["symbol"] for r in elf.syms if r["symbol"]] == ["main"], name)
        for field in FIELDS:
            row = dict(summary)
            del row[field]
            require(not checked_unused_terminators(row), "missing " + field)
            for value in (0, -1, False, float(count), str(count), count + 1):
                require(not checked_unused_terminators({**summary, field: value}), "mutated " + field)
        check.link_and_run(name, obj)

    # A dormant view may report calls only in the presence of a matching
    # declaration and an absent machine entry for every enrolled method.
    sample = dict(baseline, dormantViewMethods=2, dormantViewAbsent=2, dormantViewFailureCalls=0)
    require(checked_view_methods(sample), "closed method counts")
    needs_hook = dict(sample, dormantViewFailureCalls=1)
    require(not checked_view_methods(needs_hook), "missing termination hook")
    paired = dict(needs_hook, unusedNoreturnDeclarations=1, unusedNoreturnAbsent=1)
    require(checked_view_methods(paired), "paired method counts")
    for key, value in (("dormantViewMethods", 0), ("dormantViewAbsent", 1),
                       ("dormantViewFailureCalls", 255), ("dormantViewFailureCalls", True),
                       ("unusedNoreturnAbsent", False), ("dormantViewExtra", 0)):
        require(not checked_view_methods({**paired, key: value}), key)
    cases = {
        "definition": "[[noreturn]] void stop(){return;}" + MAIN,
        "call": LOCAL + "int main(){stop();}",
        "address": LOCAL + "int main(){auto f=&stop;return 42;}",
        "alias-call": C + "int main(){std::abort();}",
        "helper": LOCAL + "inline void unused(){stop();}" + MAIN,
        "default": LOCAL + "void f(void (*p)()=&stop);" + MAIN,
        "with-arguments": "[[noreturn]] void stop(int);" + MAIN,
        "varargs": "[[noreturn]] void stop(...);" + MAIN,
        "wrong-result": "[[noreturn]] int stop();" + MAIN,
        "overload": LOCAL + "void stop(int);" + MAIN,
        "gnu": "__attribute__((noreturn)) void stop();" + MAIN,
        "weak": '[[noreturn]] void stop() __attribute__((weak));' + MAIN,
        "rename": '[[noreturn]] void stop() asm("alias");' + MAIN,
        "conditional": "[[noreturn]] void stop() noexcept(true);" + MAIN,
        "internal": "[[noreturn]] static void stop();" + MAIN,
        "repeat": LOCAL + LOCAL + MAIN,
    }
    for key, text in cases.items():
        src = check.work / (key + ".cpp")
        src.write_text(text)
        check.run(key + "-ordinary", [*check.base, "-c", src, "-o", src.with_suffix(".ordinary.o")], 0)
        check.compile_source(key, src, "interposition")
    print("Unused termination declarations, 4 ELF comparisons,", len(cases), "paired refusals PASS")


if __name__ == "__main__":
    main()
