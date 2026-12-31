#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check Linux abort signal delivery, with an optional real CX RoPE consumer."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require


def tensor_test(check, cx, extra, cstdlib):
    cx = cx.resolve(strict=True)
    support = cx / "support"
    tensor = support / "cx/tensor"
    core = support / "cx/core"
    layout = [tensor / "layout.hpp"]
    storage = [*layout, tensor / "tensor.hpp", support / "cx/safety.hpp"]
    storage += [core / (stem + ".hpp") for stem in ("buffer", "text", "bounded", "integer_concept", "result",
                                                    "result_format", "checked_integer_ops", "bounded_order",
                                                    "utf8_validation")]
    rope = [*storage, tensor / "rope.hpp"]
    includes = check.sysroot / "usr/lib/cxc/freestanding-headers/include"
    sources = [
        (tensor / "layout.cpp", layout, []),
        (tensor / "tensor.cpp", storage, []),
        (tensor / "rope.cpp", [*rope, tensor / "cpu_detail.hpp"],
         [includes / "cx/math_power_extended.hpp", includes / "cx/math_reduced_trig.hpp"]),
        (cx / "tests/tensor_rope_unit.cpp", [*rope, cx / "tests/tensor_test.hpp"], [cstdlib]),
    ]
    objects = [check.compile_source(source, required=required, flags=("-I", support), external_inputs=headers)
               for source, headers, required in sources]
    message = (b"instrumentation: actual strided RoPE adjacent positions 2^53/2^53+1 differ "
               b"and inverse preserves values and owning tail\n")
    check.link_and_run("rope", [*objects, *extra], expected=0, stdout=message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--installed", action="store_true")
    parser.add_argument("--cx-root", type=Path)
    args = parser.parse_args()
    runtime = ROOT / "sdk/runtime"
    public = ROOT / "sdk/native-minimal/freestanding-cstdlib/include/cstdlib"
    check = NativeCheck(args.compiler, args.directory, args.runner,
                        None if args.installed else {"cstdlib": public}, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    component = check.sysroot / "usr/lib/cxc/freestanding-cstdlib"
    header = (component / "include" if args.installed else check.headers) / "cstdlib"
    require(header.read_bytes() == public.read_bytes(), "matching cstdlib header required")
    kernel = runtime / "kernel.hpp"
    providers = []
    if not args.installed:
        providers.append(check.compile_source(runtime / "native_abort.cpp", required=[kernel], symbols=["abort"],
                                              flags=["-fno-exceptions"]))
    case = ROOT / "dev/tests/fixtures/native_s40_abort/verify.cpp"
    test = check.compile_source(case, required=[header, kernel], flags=("-I", runtime))
    check.link_and_run("abnormal", [test, *providers])
    if args.installed:
        proof = json.loads((check.work / "abnormal.proof.json").read_text())["proof"]
        require(Path(proof["sdkCstdlibArchive"]) == component / "libcxrt-cstdlib.a" and
                proof["sdkCstdlibMembersSelected"] > 0, "abort must be resolved by the installed archive")
    if args.cx_root:
        tensor_test(check, args.cx_root, providers, header)


if __name__ == "__main__":
    main()
