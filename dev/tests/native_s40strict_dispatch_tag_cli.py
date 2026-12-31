#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the actual typed empty-object constructor and its one-byte ELF definition."""
from copy import deepcopy
import struct
import sys

from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck

sys.path.insert(0, str(ROOT / "sdk"))
from native_self_bootstrap import physical_elf

MAIN = "\nint main(){return 42;}\n"
TAG = """namespace app {
struct Empty { explicit constexpr Empty() = default; };
inline constexpr Empty token{};
}
"""
DEPENDENT = """namespace app {
template<class X> struct Typed { explicit constexpr Typed() = default; };
template<class X> inline constexpr Typed<X> token_for{};
}
"""


def check_tagged(check, name, source, symbol, machine, required=()):
    obj, summary, _ = check.compile_source(name, source, required=required)
    elf = Elf(obj.read_bytes())
    require(summary["inlineTagsVerified"] == 1 and summary["inlineTags"] == [{"name": symbol, "bits": 0}]
            and summary["constantValueChecks"] >= 1 and physical_elf(obj, summary)
            and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                              "machineFunctions", "abiFunctions"))
            and all(summary[k] == 0 for k in ("templateInstanceChecks", "templateCallChecks", "referenceBindings",
                                              "runtimeCallChecks", "constantCallChecks"))
            and exact_body(machine, elf.function("main", 1)), name)
    named = [s["symbol"] for s in elf.syms if s["symbol"]]
    require(sorted(named) == sorted(["main", symbol]), name)
    index = next(i for i, s in enumerate(elf.syms) if s["symbol"] == symbol)
    s = elf.syms[index]
    section = s["sectionIndex"]
    groups = [i for i, sec in enumerate(elf.sec) if sec[1] == 17 and sec[7] == index]
    require(s["binding"] == 2 and s["type"] == 1 and s["visibility"] == 0 and s["size"] == 1 and s["value"] == 0
            and elf.names[section] == ".rodata" and elf.sec[section][2] == 0x202
            and elf.sec[section][8] == 16 and elf.content(section) == bytes(1)
            and len(groups) == 1 and elf.content(groups[0]) == struct.pack("<II", 1, section), name)
    check.link_and_run(name, obj)
    return obj, summary, elf.sec[section][4]


def controls():
    yield "field", TAG.replace("Empty {", "Empty { int number=0;")
    yield "implicit", TAG.replace("explicit ", "")
    yield "custom", TAG.replace("= default;", "{}")
    yield "conditional", TAG.replace("explicit ", "explicit(true) ")
    yield "align", TAG.replace("struct Empty", "struct alignas(16) Empty")
    yield "deferred", TAG.replace("inline constexpr Empty", "inline const Empty")
    yield "copy", TAG.replace("token{};", "token{}; inline constexpr Empty duplicate=token;")
    yield "second", TAG.replace("token{};", "token{}; inline constexpr Empty duplicate{};")
    yield "member", DEPENDENT.replace("Typed {", "Typed { int number=0;")
    yield "argument", DEPENDENT.replace("Typed<X>", "Typed<int>")
    yield "alias", DEPENDENT + "using T = app::Typed<int>;"
    yield "canonical", DEPENDENT + "template<class T> int observe(app::Typed<T>*);"
    yield "use", DEPENDENT + "int use(){return sizeof(app::token_for<int>);}"
    yield "explicit", DEPENDENT + "template struct app::Typed<int>;"
    yield "runtime", TAG + "int use(){app::Empty local{};return sizeof(local);}"
    yield "address", TAG + "int use(){auto p=&app::token;return p!=nullptr;}"


def main():
    check = StrictCheck(__doc__)
    control, _, _ = check.compile_source("control", MAIN)
    machine = Elf(control.read_bytes()).function("main", 1)
    obj, summary, offset = check_tagged(check, "tag", TAG + DEPENDENT + MAIN, "_ZN3app5tokenE", machine)
    require(summary["constantValueChecks"] == 1, "count")
    check.run("tag-lowir", [*check.base, "-S", "-emit-lowir", check.work / "tag.cpp",
                            "-o", check.work / "tag.lowir"], 0)
    # Mutate copies only. Never trust the safety summary in isolation.
    for label in ("bits", "identity", "omit", "duplicate", "count", "classify"):
        v = deepcopy(summary)
        if label == "bits":
            v["inlineTags"][0]["bits"] = 1
        elif label == "identity":
            v["inlineTags"][0]["name"] += "2"
        elif label == "omit":
            del v["inlineTags"], v["inlineTagsVerified"]
        elif label == "duplicate":
            v["inlineTags"] *= 2
            v["constantValueChecks"] = v["inlineTagsVerified"] = 2
        elif label == "count":
            v["inlineTagsVerified"] = 0
        else:
            v["inlineConstants"] = v.pop("inlineTags")
            v["inlineConstantsVerified"] = v.pop("inlineTagsVerified")
        require(not physical_elf(obj, v), label)
    copy = check.work / "changed-tag.o"
    data = bytearray(obj.read_bytes())
    data[offset] ^= 1
    copy.write_bytes(data)
    require(not physical_elf(copy, summary), "altered tag")
    for name, text in controls():
        src = check.work / (name + ".cpp")
        src.write_text(text + MAIN)
        check.run(name + "-ordinary", [*check.base, "-c", src, "-o", check.work / (name + ".control.o")], 0)
        refused = {
            "deferred": "global object", "second": "global object", "member": "template declaration",
            "argument": "dispatch tag", "canonical": "dispatch tag", "explicit": "dispatch tag",
            "alias": "specialization of declaration-only dispatch tag", "use": "dispatch tag",
            "address": "scalar",
        }
        check.compile_source(name, src, refused.get(name, "class declaration"))
    print("One proved weak dispatch tag, 7 physical and", len(list(controls())), "ordinary-positive source controls")


if __name__ == "__main__":
    main()
