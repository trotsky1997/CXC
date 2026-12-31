#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Refuse foreign demands on selected decimal conversion helpers."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


# Keep the original overloads and the actual arguments in scope. A
# second caller must not be covered by an existing per-owner demand.
def controls():
    record = "cx::detail::fp::representation"
    number = "cx::detail::fp::binary<float>"
    for name, body in (
        ("read", f"inline auto extra(const {record}& r){{return r.length();}}"),
        ("address", f"inline auto extra(){{return &{record}::length;}}"),
        ("construct", f"inline void extra(float v){{{record} body(v);}}"),
        ("twice", f"inline void extra(float v){{{record} a(v), b(v);}}"),
        ("other", f"inline void extra(double v){{{record} body(v);}}"),
        ("precision", f"inline void extra(double v){{{record} body(v,{{}},17);}}"),
        ("hex", f"inline void extra({record}& r, {number} x){{r.hex(x,3,false);}}"),
        ("copy", f"inline void extra(const {number}& r){{auto x=r;(void)x;}}"),
        ("digits", "inline void extra(){cx::detail::fp::digits<792> d;}"),
        ("midpoint", "inline int extra(const cx::detail::fp::digits<792>& d){"
                     "return cx::detail::fp::shortest(d,5,0,false,9);}"),
        ("length", "inline auto extra(int point){return cx::detail::fp::exp_length(point-1);}"),
    ):
        yield name, body + MAIN
    yield "live", f"int main(){{{record} x(3.5f); return int(x.length());}}"


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--with-string-client", action="store_true",
                        help="Require the full Strict string client before testing its additional callers")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        headers = check.headers / "cx"
    prefix = "#include <string>\n" if args.with_string_client else "#include <cx/decimal_representation.hpp>\n"
    required = [headers / "decimal_representation.hpp", headers / "decimal_digits_core.hpp"]
    if args.with_string_client:
        required.append(headers / "native_char_string.hpp")
    baseline, _, _ = check.compile_source("baseline", MAIN)
    obj, summary, _ = check.compile_source("witness", prefix + MAIN, required=required)
    methods = summary["dormantDecimalMethods"]
    require(methods == summary["dormantDecimalAbsent"]
            and (methods >= 14 if args.with_string_client else methods == 7)
            and all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                              "machineFunctions", "abiFunctions"))
            and summary["runtimeCallChecks"] == 0 and physical_elf(obj, summary)
            and exact_body(Elf(baseline.read_bytes()).function("main", 1), Elf(obj.read_bytes()).function("main", 1)),
            "a dormant formatter changed the live program")
    check.link_and_run("witness", obj)
    cases = list(controls())
    for name, body in cases:
        path = check.work / f"{name}.cpp"
        path.write_text(prefix + body)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        check.compile_source(name, path, "")
    print(methods, "verified absent decimal helpers,", len(cases), "ordinary-compiled refusals")


if __name__ == "__main__":
    main()
