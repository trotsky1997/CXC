#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check Native selected math on the x86-64 target and real front-end consumers."""
import argparse
import json
import subprocess
from pathlib import Path

from native_s40_check import ROOT, NativeCheck, require
from native_s40_elementary_reference import verify
from native_s40_trig_reference import verify_extended
from native_s40_power_reference import verify_power

RUNTIME = ROOT / "sdk/runtime"
PROVIDERS = ("math_sqrt", "math_scale", "basic_math", "math_roundeven",
             "math_exp", "math_log", "math_near_zero", "math_hyperbolic", "math_geometry",
             "math_next", "math_error_functions", "math_reduced_trig", "math_power_extended")
HEADERS = {"cmath": ROOT / "sdk/native-minimal/freestanding-headers/include/cmath"}
for name in PROVIDERS:
    HEADERS[f"cx/{name}.hpp"] = RUNTIME / f"include/cx/{name}.hpp"


def check_archive(archive, work):
    exports = {
        "basicmath.obj": ("ceil", "copysign", "fabs", "floor", "round", "trunc"),
        "scale.obj": ("frexp", "ldexp", "modf", "scalbn"),
        "sqrt.obj": ("sqrt",),
        "roundeven.obj": ("roundeven",),
        "exp.obj": ("exp", "exp2"),
        "log.obj": ("log", "log2"),
        "nearzero.obj": ("expm1", "log1p"),
        "hyperbolic.obj": ("sinh", "cosh", "tanh"),
        "geometry.obj": ("hypot", "pow"),
        "next.obj": ("nextafter", "logb"),
        "erf.obj": ("erf", "erfc"),
        "trigs.obj": ("cx_native_sin", "cx_native_cos"),
        "power80.obj": ("cx_native_powl",),
        "abort.obj": ("abort",),
    }
    members = subprocess.check_output(["ar", "t", archive], text=True).splitlines()
    require(members == ["mkdtemp.obj", "alloc.obj", "strto.obj", "float_parse.obj", *exports],
            f"unexpected installed cstdlib members {members}")
    symbols = subprocess.check_output(["nm", "-A", "-g", "--defined-only", archive], text=True)
    (work / "math-archive.nm").write_text(symbols)
    actual = {name: [] for name in exports}
    for row in symbols.splitlines():
        member, address = row.rsplit(":", 2)[-2:]
        if member in actual:
            _, kind, name = address.split()
            require(kind == "T", f"non-strong definition {row}")
            actual[member].append(name)
    for member, names in exports.items():
        suffixes = {"trigs.obj": ("", "f", "l"), "power80.obj": ("",), "abort.obj": ("",)}.get(member, ("", "f"))
        expected = sorted(name + suffix for name in names for suffix in suffixes)
        require(sorted(actual[member]) == expected, f"wrong exports {member} {actual[member]}")
    return len(members)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true", help="Require the installed headers and archives alone")
    args = parser.parse_args()
    # The native analyzer also exchanges the array and index operands.
    reduction = "cx/math_trig_reduction.hpp"
    source = {**HEADERS, reduction: RUNTIME / "include" / reduction, "cx/math_binary.hpp": RUNTIME / "include/cx/math_binary.hpp",
              "utility": HEADERS["cmath"].with_name("utility")}
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else source, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    root = check.sysroot / "usr/lib/cxc/freestanding-headers/include" if args.installed else check.headers
    required = [root / name for name in HEADERS]
    for name, path in HEADERS.items():
        require((root / name).read_bytes() == path.read_bytes(), f"header mismatch {name}")
    objs = []
    if not args.installed:
        for name in PROVIDERS:
            deps = [root / f"cx/{name}.hpp"]
            if name != "basic_math":
                deps.append(root / "cx/math_binary.hpp")
            if name == "math_reduced_trig":
                deps.append(root / reduction)
            objs.append(check.compile_source(RUNTIME / f"{name}.cpp", required=deps))
    test = ROOT / "dev/tests/fixtures/native_s40_frontend_primitives/math.cpp"
    obj = check.compile_source(test, required=required)
    check.link_and_run("math", [obj, *objs])
    elementary = check.compile_source(test.with_name("elementary_math.cpp"), required=required)
    samples = check.work / "elementary.bin"
    check.link_and_run("elementary", [elementary, *objs], args=(samples,))
    verify(samples)
    extended = check.compile_source(test.with_name("extended_trig.cpp"), required=required)
    pairs = check.work / "extended_trig.bin"
    check.link_and_run("extended_trig", [extended, *objs], args=(pairs,))
    verify_extended(pairs, RUNTIME / "math_reduced_trig.cpp")
    power = check.compile_source(test.with_name("extended_power.cpp"), required=required)
    powers = check.work / "extended_power.bin"
    check.link_and_run("extended_power", [power, *objs], args=(powers,))
    verify_power(powers)
    if args.installed:
        proof = json.loads((check.work / "elementary.proof.json").read_text())["proof"]
        archive = check.sysroot / "usr/lib/cxc/freestanding-cstdlib/libcxrt-cstdlib.a"
        require(Path(proof["sdkCstdlibArchive"]) == archive and proof["sdkCstdlibMembersSelected"] >= 11,
                "expected the selected runtime providers from the validated cstdlib archive")
        power_proof = json.loads((check.work / "extended_power.proof.json").read_text())["proof"]
        require(Path(power_proof["sdkCstdlibArchive"]) == archive and power_proof["sdkCstdlibMembersSelected"] > 0,
                "extended power must use an installed cstdlib provider")
        require(proof["sdkCstdlibMembersDecoded"] == power_proof["sdkCstdlibMembersDecoded"] ==
                check_archive(archive, check.work),
                "link proof does not account for every installed cstdlib member")
    for name in ("sema/constant_expressions", "sema/constant_statements", "sema/analyzer_expressions",
                 "sema/floating/binary128_host", "opt/scalar_fold", "lower/soft_float_lowering"):
        check.compile_source(ROOT / f"dev/src/{name}.cpp", required=required)


if __name__ == "__main__":
    main()
