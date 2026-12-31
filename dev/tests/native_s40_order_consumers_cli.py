#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the compiler's production users of the selected Native ordering algorithms."""
import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="Linux x64 runner preserving absolute paths and cwd")
    parser.add_argument("--suite", choices=("intervals", "partitions"), help="Default runs both suites")
    parser.add_argument("--installed", action="store_true", help="Verify installed headers without an overlay")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=None if args.installed else {
        "algorithm": ROOT / "sdk/native-minimal/freestanding-headers/include/algorithm",
        "cx/algorithm_primitives.hpp": ROOT / "sdk/runtime/include/cx/algorithm_primitives.hpp",
    })
    order = [check.order_header("algorithm"), check.order_header("cx/algorithm_primitives.hpp")]
    cases = ROOT / "dev/tests/fixtures"
    if args.suite in (None, "intervals"):
        api = ROOT / "dev/src/sema/c_initializer_intervals.h"
        provider = check.compile_source(api.with_suffix(".cpp"), required=[api, *order])
        consumer = check.compile_source(cases / "native_initializer_intervals/main.cpp", "intervals", required=[api])
        check.link_and_run("initializer-intervals", [provider, consumer])

    if args.suite in (None, "partitions"):
        source = ROOT / "dev/src/gpu_compile"
        api = source / "strict_fact_partitions.hpp"
        objects = [check.compile_source(api.with_suffix(".cpp"), required=[api, *order])]
        for name in ("strict_facts", "stages", "stages_cpu"):
            objects.append(check.compile_source(source / (name + ".cpp")))
        objects.append(check.compile_source(cases / "native_partition_order/main.cpp", "partitions", required=[api]))
        check.link_and_run("partition-order", objects)


if __name__ == "__main__":
    main()
