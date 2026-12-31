#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise local unsigned definitions, including the target ordinal count."""
import argparse
import copy
import json
import struct
import sys
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require

sys.path.insert(0, str(ROOT / "sdk"))
import native_self_bootstrap as sdk


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]

    def test(name, decl, values=(), body="return 42;"):
        src = c.work / (name + ".cpp")
        obj, rsp = src.with_suffix(".obj"), src.with_suffix(".jsonl")
        src.write_text(decl + "\nint main(){" + body + "}\n")
        if not values:
            c.compile_source(src, name + "-ordinary", course_object=True)
        c.run(name, [*c.base, "--strict", f"--safety-report={rsp}", "-c", src, "-o", obj],
              expected=int(not values))
        if not values:
            rows = [json.loads(x) for x in rsp.read_bytes().splitlines()]
            require(not obj.exists() and not rows[-1]["accepted"] and
                    any(r.get("code") == "CXN0001" for r in rows), name)
            return
        _, s = sdk.strict_safety(rsp)
        require(s["privateUnsignedVerified"] == len(values) and
                sorted(row["bits"] for row in s["privateUnsigned"]) == sorted(values), name)
        require(s["accepted"] and sdk.physical_elf(obj, s), name)
        c.link_and_run(name + "-check", [obj])
        return obj, s

    model = (ROOT / "dev/src/target_model.h").read_text().splitlines()
    defs = [row for row in model if row.startswith(("constexpr unsigned ", "const unsigned ")) and row.endswith(";")]
    require(len(defs) == 3, "source inventory changed")
    source = '#include "target_model_target.h"\nnamespace target_model {\n' + "\n".join(defs) + "\n}\n"
    obj, s = test("model", source, [8, 128, 9])
    test("limits", "namespace words { constexpr unsigned a = 0; constexpr unsigned b = 4294967295u; }",
         [0, 4294967295])
    test("read", "namespace w { constexpr unsigned x=42; }\nunsigned f(){return w::x;}", [42])
    test("roles", "namespace numbers { constexpr unsigned low=31; inline constexpr unsigned high=32u; }", [31])
    test("ordinals", "namespace n { enum class Direction:unsigned char {A,B,C,D}; "
         "const unsigned count=static_cast<unsigned>(Direction::D)+1; }", [4])

    for prop in ("missing", "extra", "value", "duplicate", "binding", "signed", "type"):
        row = copy.deepcopy(s)
        group = row["privateUnsigned"]
        if prop == "missing":
            del row["privateUnsigned"], row["privateUnsignedVerified"]
        elif prop == "extra":
            group[0]["extra"] = 1
        elif prop == "value":
            group[0]["bits"] ^= 1
        elif prop == "duplicate":
            group[1]["name"] = group[0]["name"]
        elif prop == "binding":
            row["inlineConstants"] = row.pop("privateUnsigned")
            row["inlineConstantsVerified"] = row.pop("privateUnsignedVerified")
        else:
            group[0]["bits"] = -1 if prop == "signed" else True
        require(not sdk.physical_elf(obj, row), "altered report " + prop)

    data = obj.read_bytes()
    table = struct.unpack_from("<Q", data, 40)[0]
    stride, n = struct.unpack_from("<HH", data, 58)
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, table + j * stride) for j in range(n)]
    ro, = [r for r in sections if r[1:3] == (1, 2)]
    require(ro[5] == 12, "private extent")
    temp = c.work / "changed.obj"
    for i in range(ro[4], ro[4] + ro[5]):
        damaged = bytearray(data)
        damaged[i] ^= 1
        temp.write_bytes(damaged)
        require(not sdk.physical_elf(temp, s), "altered data")
    temp.unlink()

    for name, decl in (
        ("wrapped", "constexpr unsigned n=-1;"),
        ("copy", "constexpr unsigned x=1; constexpr unsigned n=x;"),
        ("large", "constexpr unsigned n=4294967296ull;"),
        ("mutable", "unsigned n=1;"),
        ("alignment", "alignas(8) constexpr unsigned n=42;"),
        ("volatile", "const volatile unsigned n=42;"),
        ("signed", "constexpr int n=42;"),
        ("runtime", "unsigned g();const unsigned n=g();"),
        ("sum", "constexpr unsigned n=21+21;"),
    ):
        test(name, "namespace n{" + decl + "}")
    test("address", source, body="const unsigned* p=&target_model::kTargetCount;return *p;")
    test("cast", source.replace("+ 1;", "+ 2;"))
    test("member", source.replace("static_cast<unsigned>", "static_cast<unsigned char>"))
    print("Strict local unsigned values passed, 5 executions and 31 controls")


if __name__ == "__main__":
    main()
