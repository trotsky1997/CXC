#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Strict declaration proof for the real cstddef and renamed integral projections."""

import argparse
import hashlib
import json
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require


FAMILY = """namespace n {
enum class unit : unsigned char {zero, one};
namespace guide {
template<class I, class T, bool Gate=__is_integral(I)> struct retain {};
template<class I, class T> struct retain<I,T,true> { using member=T; };
template<class I, class T> using projection=typename retain<I,T>::member;
}
template<class I>
constexpr guide::projection<I,I> convert(unit value) noexcept {
    return static_cast<I>(value);
}
template<class I>
constexpr guide::projection<I,unit> operator<<(unit value,I shift) noexcept {
    return static_cast<unit>(static_cast<unsigned int>(value)<<shift);
}
template<class I>
constexpr guide::projection<I,unit> operator>>(unit value,I shift) noexcept {
    return static_cast<unit>(static_cast<unsigned int>(value)>>shift);
}
template<class I>
constexpr guide::projection<I,unit&> operator<<=(unit& value,I shift) noexcept {
    return value=value<<shift;
}
template<class I>
constexpr guide::projection<I,unit&> operator>>=(unit& value,I shift) noexcept {
    return value=value>>shift;
}
}
"""
MAIN = "int main(){return 42;}\n"
SDK_SOURCE = "#include <cstddef>\n"


OPERATORS = """namespace bits {
enum class E : unsigned char {};
constexpr E operator|(E a, E b) noexcept {
    return static_cast<E>(static_cast<unsigned int>(a) | static_cast<unsigned int>(b));
}
constexpr E operator~(E a) noexcept {
    return static_cast<E>(~static_cast<unsigned int>(a));
}
constexpr E& operator|=(E& a, E b) noexcept {return a=a|b;}
}
"""


def mutations():
    for label, old, new in (
        ("unrelated-default", "__is_integral(I)", "__is_integral(T)"),
        ("non-integral-default", "__is_integral(I)", "__is_enum(I)"),
        ("overridden-default", "retain<I,T>::member", "retain<I,T,true>::member"),
        ("other-selection", "retain<I,T,true>", "retain<I,T,false>"),
        ("different-result", "using member=T;", "using member=I;"),
        ("swapped-alias", "typename retain<I,T>", "typename retain<T,I>"),
        ("stateful-primary", "struct retain {};", "struct retain { int state; };"),
        ("wrong-direction", "(value)<<shift", "(value)>>shift"),
        ("different-compound", "value=value>>shift", "value=value<<shift"),
        ("side-effect", "return static_cast<I>", "static int calls; ++calls; return static_cast<I>"),
    ):
        require(FAMILY.count(old) == 1, label)
        yield label, FAMILY.replace(old, new) + MAIN
    for label, old, new in (
        ("bit-other-argument", "(a) |", "(b) |"),
        ("bit-wrong-operation", "(a) |", "(a) ^"),
        ("bit-narrow-cast", "unsigned int>(b)", "unsigned short>(b)"),
        ("bit-other-unary", "~static_cast", "-static_cast"),
        ("bit-duplicate", "return a=a|b", "return a=b|b"),
        ("bit-other-write", "return a=a|b", "return a=b|a"),
        ("bit-state", "return a=a|b", "a=b; return a=a|b"),
        ("bit-no-spec", "noexcept {return", "{return"),
    ):
        require(OPERATORS.count(old) == 1, label)
        yield label, FAMILY + OPERATORS.replace(old, new) + MAIN
    yield "bit-demand", FAMILY + OPERATORS + "int main(){return int(bits::E{2}|bits::E{40});}\n"
    yield "bit-address", FAMILY + OPERATORS + "int main(){auto f=&bits::operator|;return 42;}\n"
    yield "explicit-selector", FAMILY + "template struct n::guide::retain<int,int>;\n" + MAIN
    yield "explicit-projection", FAMILY + "template int n::convert<int>(n::unit) noexcept;\n" + MAIN
    yield "unevaluated", FAMILY + "using Output=decltype(n::convert<int>(n::unit::one));\n" + MAIN
    yield "evaluated", FAMILY + "int main(){return n::convert<int>(n::unit::one)+41;}\n"
    yield "real-selection", SDK_SOURCE + "int main(){return std::to_integer<int>(std::byte{42});}\n"


def strict(check, label, text, reject=False):
    source = check.work / (label + ".cpp")
    source.write_text(text)
    if reject:
        # Every refusal must first compile as ordinary C++ on this exact driver.
        check.compile_source(source, label + "-ordinary", course_object=True)
    obj = source.with_suffix(".obj")
    proof = source.with_suffix(".safety.jsonl")
    deps = source.with_suffix(".deps.json")
    check.run(label, [*check.base, "--strict", f"--safety-report={proof}", f"--dependency-facts={deps}",
                      "-c", source, "-o", obj], expected=int(reject))
    rows = [json.loads(line) for line in proof.read_text().splitlines()]
    summary, = (row for row in rows if row["kind"] == "summary")
    if reject:
        reasons = [row["message"] for row in rows if row.get("code") == "CXN0001" and row.get("unsupported")]
        require(not summary["accepted"] and not obj.exists() and reasons, (label, rows))
        if label in {"unevaluated", "evaluated", "explicit-projection", "explicit-selector", "real-selection"}:
            require(any("declaration-only integral" in reason for reason in reasons), (label, reasons))
        return
    require(summary["accepted"] and summary["objectBytes"] == obj.stat().st_size and
            all(summary["validated" + k] for k in ("LowIR", "ABI", "Machine", "Object")), (label, summary))
    require(all(summary[k] == 1 for k in ("functions", "sourceFunctionsChecked", "machineFunctions",
            "abiFunctions", "typeOnlyForwardAliasChecks", "typeOnlySelectorEmptyPrimaryChecks",
            "typeOnlyTemplateAliasChecks", "typeOnlyTemplatePartialChecks")) and
            summary["typeOnlyTemplateChecks"] == 2 and summary["lookupIdentityChecks"] >= 5, (label, summary))
    if label == "bits":
        require(summary["enumBitwiseDeclarationChecks"] == 3, "missing renamed operators")
    data = json.loads(deps.read_text())
    require(data["accepted"] and data["complete"] and data["safety"] == "strict" and
            data["object"] == str(obj) and data["source"] == str(source), data)
    if text.startswith(SDK_SOURCE):
        require(summary["enumBitwiseDeclarationChecks"] == 7, "missing real byte operators")
        for header in ("cstddef", "stddef.h"):
            row, = (i for i in data["inputs"] if Path(i["path"]).name == header)
            path = Path(row["path"]).resolve(strict=True)
            original = ROOT / "sdk/native-minimal/include" / header
            require(path.is_relative_to(check.sysroot) and
                    hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"] ==
                    hashlib.sha256(original.read_bytes()).hexdigest(), row)
    check.link_and_run(label, [obj])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    strict(check, "renamed", FAMILY + MAIN)
    strict(check, "bits", FAMILY + OPERATORS + MAIN)
    strict(check, "cstddef", SDK_SOURCE + MAIN)
    for label, text in mutations():
        strict(check, label, text, reject=True)
    print("Strict integral projections and ordinary controls PASS")


if __name__ == "__main__":
    main()
