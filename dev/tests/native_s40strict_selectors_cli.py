#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Non-emission of a typed constexpr graph and independent ordinary execution."""
import argparse
import json
import sys
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


def model():
    # Preserve the real record, conditional and demand declarations.
    # Text lookup belongs to a separate proof domain.
    s = (ROOT / "dev/src/target_model.h").read_text()
    return ('#include "target_model_records.h"\n#include "target_model_target.h"\n' +
            s[s.index("namespace target_model {"):s.index("inline WasmFunctionAttribute")] +
            s[s.index("struct Description"):s.index("inline const char* spelling")] + "}\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]

    def check(label, unit, measures=None, body="return 42;"):
        src = c.work / (label + ".cpp")
        src.write_text(unit + "\nint main(){" + body + "}\n")
        obj = src.with_suffix(".obj")
        report = src.with_suffix(".jsonl")
        ordinary = None
        if not measures:
            ordinary = c.compile_source(src, label + "-ordinary", course_object=True)
        c.run(label, [*c.base, "--strict", f"--safety-report={report}", "-c", src, "-o", obj],
              expected=int(not measures))
        rows = [json.loads(x) for x in report.read_bytes().splitlines()]
        s = rows[-1]
        if not measures:
            require(s["accepted"] is False and not obj.exists() and
                    any(r.get("code") == "CXN0001" for r in rows), label)
            return ordinary, s
        keys = ("Functions", "NotLowered", "Edges", "Calls", "Initializers")
        require(tuple(s["selector" + key] for key in keys) == measures, label)
        require(s["selectorExpressions"] >= sum(measures) and s["accepted"] and sdk.physical_elf(obj, s), label)
        require(s["functions"] == s["sourceFunctionsChecked"] == s["machineFunctions"] == 1 and
                s["abiCalls"] == s["machinePrunedFunctions"] == s["objectLifetimeChecks"] == 0, label)
        c.link_and_run(label + "-check", [obj])

    src = model()
    expected = (17, 17, 21, 29, 10)
    check("production-declarations", src, expected)
    check("renamed", src.replace("is_wasm", "is_portable").replace("data_layout", "model_of")
          .replace("Description", "MachineInfo"), expected)
    check("shared", """
    namespace v {
    enum class Kind : unsigned char { A, B, C };
    constexpr bool select(Kind k){return k == Kind::B;}
    constexpr unsigned value(Kind k){return select(k) ? 41 : 42;}
    constexpr unsigned run(Kind k){return select(k) ? value(k) : value(k);}
    }""", (3, 3, 3, 4, 0))

    # Direct use makes the complete reachable chain live. Only 14 of
    # the 17 definitions remain eligible for declaration-only checks.
    obj, live = check("demand", src, body="""
      const auto layout = target_model::data_layout(target_model::Target::Linux);
      return layout.long_bytes==8 && layout.pointer_bytes==8 && layout.long_double_bytes==16 ? 42 : 1;
    """)
    require(live["selectorFunctions"] == 14 and not live["selectorNotLowered"], "transitive demand")
    c.link_and_run("ordinary-interop", [obj])
    check("address", src, body="auto fn=&target_model::data_layout;return fn?42:1;")
    check("direct", src, body="return target_model::is_wasm(target_model::Target::Linux)?1:42;")
    changes = {
        "divide": ("width <= 8 ?", "(width / width) <= 8 ?"),
        "shift": ("width <= 8 ?", "(width << width) <= 8 ?"),
        "loop": ("return width <= 8", "while(width>8)--width;return width <= 8"),
        "write": ("return width <= 8", "return (width=1) <= 8"),
        "mutator": ("return width <= 8", "return ++width <= 8"),
        "alias": ("return width <= 8", "const unsigned& ref=width; return ref <= 8"),
        "pointer": ("return width <= 8", "return *(&width) <= 8"),
        "recursive": ("8 : bit_int_bytes(width);", "8 : bit_int_alignment(target,width);"),
        "alternate": ("? 8 : bit_int_bytes(width);", "? 8 : 16u/width;"),
        "narrow": ("std::uint8_t(16)", "std::uint8_t(256)"),
        "unsigned-mask": ("bytes & (bytes - 1)", "bytes & (bytes % 1)"),
        "external": ("return width <= 8", "extern unsigned other(unsigned);return other(width) <= 8"),
        "member": ("describe(target).environment", "(&describe)(target).environment"),
        "capture": ("is_wasm(target), is_wasm(target)", "is_wasm(target), [&]{return is_wasm(target);}()"),
    }
    for name, (pattern, replacement) in changes.items():
        require(src.count(pattern) == 1, name + " source changed")
        check(name, src.replace(pattern, replacement))
    print("Strict dormant value calls, exact candidate membership and aggregate selectors passed")


if __name__ == "__main__":
    main()
