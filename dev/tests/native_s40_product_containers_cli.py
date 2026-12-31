#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise CX stack, deque, array, rotation and derived owner consumers."""
import argparse
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--compiler", required=True, type=Path)
    ap.add_argument("--directory", required=True, type=Path)
    ap.add_argument("--runner", type=Path)
    ap.add_argument("--cx-root", type=Path, help="Also exercise CX's vendored ordered JSON implementation")
    ap.add_argument("--installed", action="store_true")
    args = ap.parse_args()
    sdk = ROOT / "sdk"
    components = {"stack": "memory", "deque": "memory", "cx/native_unique_ptr.hpp": "memory",
                  "iterator": "headers", "bit": "headers", "cx/array.hpp": "headers",
                  "cx/native_vector.hpp": "vector"}
    sources = {name: (sdk / "runtime/include" if name.startswith("cx/")
                      else sdk / ("native-minimal/freestanding-" + component) / "include") / name
               for name, component in components.items()}
    check = NativeCheck(args.compiler, args.directory, args.runner, None if args.installed else sources, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    required = []
    for name, component in components.items():
        installed = check.sysroot / "usr/lib/cxc" / ("freestanding-" + component) / "include"
        path = (installed if args.installed else check.headers) / name
        require(path.read_bytes() == sources[name].read_bytes(), f"stale SDK header {name}")
        required.append(path)
    fixtures = ROOT / "dev/tests/fixtures"
    obj = check.compile_source(fixtures / "native_product_containers/main.cpp", required=required)
    check.link_and_run("product-containers", [obj])
    array_header = next(path for path in required if path.name == "array.hpp")
    check.reject_semantic(fixtures / "native_selected_array/get_out_of_bounds.cpp",
                          "static assertion failed", location=array_header)
    vector_header = next(path for path in required if path.name == "native_vector.hpp")
    check.reject_semantic(fixtures / "native_generalized_vector/throwing_move.cpp",
                          "static assertion failed", location=vector_header)
    if args.cx_root:
        cx = args.cx_root.resolve(strict=True)
        support, vendor = cx / "support", cx / "third_party/include"
        headers = [support / "cx" / f"json_{name}.hpp"
                   for name in ("profile", "linux_path", "hex", "decimal", "ascii")]
        headers.append(vendor / "nlohmann/json.hpp")
        obj = check.compile_source(fixtures / "native_product_containers/ordered.cpp",
                                   flags=("-I", support, "-I", vendor), required=[vector_header],
                                   external_inputs=headers)
        check.link_and_run("ordered", [obj])


if __name__ == "__main__":
    main()
