#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Keep decimal floating methods, choice records and bit casts closed to other callers."""
from native_s40_check import ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf, exact_body
from native_s40_strict_check import StrictCheck
from native_s40strict_dispatch_tag_cli import MAIN, physical_elf


def controls():
    for item, storage in (("float", "unsigned"), ("double", "unsigned long")):
        owner = f"cx::detail::fp::binary<{item}>"
        for name, body in (
            ("cast", f"inline auto extra({item} x){{return std::bit_cast<{storage}>(x);}}"),
            ("same", f"inline bool extra(){{return std::is_same_v<{item},double>;}}"),
            ("storage", f"inline int extra(){{return sizeof({owner});}}"),
            ("initial", f"inline void extra({item} v){{{owner} x(v);}}"),
            ("member", f"inline auto extra(const {owner}& x){{return x.scale();}}"),
            ("twice", f"inline auto extra(const {owner}& x){{return x.magnitude()+x.magnitude();}}"),
            ("constant", f"inline int extra(){{return {owner}::fraction();}}"),
            ("address", f"inline auto extra(){{return &{owner}::scale;}}"),
            ("address-cast", f"inline auto extra(){{return &std::bit_cast<{storage},{item}>;}}"),
        ):
            yield name + "-" + item, body + MAIN
    yield "width", "inline int extra(unsigned long n){return std::bit_width(n);}" + MAIN
    yield "open-width", "inline auto extra(){return &std::bit_width<unsigned long>;}" + MAIN
    yield "other-width", "inline int extra(unsigned n){return std::bit_width(n);}" + MAIN
    yield "selector", "using extra=std::conditional_t<true,unsigned,unsigned long>;" + MAIN
    yield "selector-false", "using extra=std::conditional_t<false,unsigned,unsigned long>;" + MAIN
    # An explicit reuse of the same satisfaction value must stay visible.
    yield "width-concept", "static_assert(std::selected_unsigned_bits<unsigned long>);" + MAIN
    yield "width-companion", "static_assert(std::selected_unsigned_bits<unsigned>);" + MAIN
    yield "width-rejected", "static_assert(!std::selected_unsigned_bits<long>);" + MAIN
    yield "runtime", "int main(){return cx::detail::fp::binary<float>(1.f).scale();}"


def main():
    parser = StrictCheck.parser(__doc__)
    parser.add_argument("--with-string-client", action="store_true",
                        help="Require the complete string header and all selected floating methods")
    args = parser.parse_args()
    check = StrictCheck(__doc__, args)
    if check.sysroot:
        headers = check.sysroot / "usr/lib/cxc/freestanding-string/include/cx"
        bits = check.headers / "bit"
    else:
        check.base += ["-ffreestanding"]
        for directory in sorted((ROOT / "sdk/native-minimal").glob("freestanding-*/include")):
            check.base += ["-I", directory]
        headers = check.headers / "cx"
        bits = ROOT / "sdk/native-minimal/freestanding-headers/include/bit"
    required = [headers / "decimal_representation.hpp", bits]
    if args.with_string_client:
        required.append(headers / "native_char_string.hpp")
    prefix = "#include <string>\n" if args.with_string_client else "#include <cx/decimal_representation.hpp>\n"
    base, _, _ = check.compile_source("baseline", MAIN)
    witness, proof, _ = check.compile_source("positive", prefix + MAIN, required=required)
    methods = proof["dormantDecimalMethods"]
    # Seven original helpers, seven selected formatting methods,
    # two sets of twelve binary members and three bit operations.
    require(methods == proof["dormantDecimalAbsent"] and (methods >= 41 if args.with_string_client else methods == 7)
            and all(proof[k] == 1 for k in ("functions", "sourceFunctionsChecked", "runtimeFunctionChecks",
                                            "machineFunctions", "abiFunctions"))
            and proof["runtimeCallChecks"] == 0 and physical_elf(witness, proof)
            and exact_body(Elf(base.read_bytes()).function("main", 1), Elf(witness.read_bytes()).function("main", 1)),
            "dormant floating operations must not alter live code")
    check.link_and_run("positive", witness)
    refused = 0
    aliases = 0
    cases = list(controls())
    for name, consumer in cases:
        path = check.work / f"{name}.cpp"
        path.write_text(prefix + consumer)
        check.run(name + "-ordinary", [*check.base, "-c", path, "-o", path.with_suffix(".ordinary.o")], 0)
        # A type-only conditional alias, on its own, is already legal.
        # The selected specializations close the additional requests from
        # their member declarations, and reject a hit on the same key.
        if not args.with_string_client and name in ("selector", "selector-false"):
            _, observed, _ = check.compile_source(name, path, required=required)
            require(observed["dormantDecimalMethods"] == observed["dormantDecimalAbsent"] == methods
                    and observed["runtimeCallChecks"] == 0, "unused alias activated a conversion")
            aliases += 1
        else:
            check.compile_source(name, path, "")
            refused += 1
    print(methods, "absent decimal helpers,", aliases, "legal aliases,", refused, "ordinary-compiled uses refused")


if __name__ == "__main__":
    main()
