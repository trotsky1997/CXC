#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the selected Native string, ordering and heterogeneous lookup on Linux x64."""
import argparse
import json
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require, selected_order_headers

FIXTURES = ROOT / "dev/tests/fixtures"
CASES = FIXTURES / "native_selected_order_splice"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path, help="Linux x64 runner preserving absolute paths and cwd")
    parser.add_argument("--installed", action="store_true", help="Verify installed headers without an overlay")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, headers=None if args.installed else selected_order_headers())
    check.base.extend(["-nostdinc", "-nostdinc++"])
    for name, source, required in (
        ("order", CASES / "main.cpp", ["algorithm", "cx/algorithm_primitives.hpp", "cx/native_char_string.hpp"]),
        ("owners", CASES / "heap_owners.cpp", ["algorithm", "cx/algorithm_primitives.hpp"]),
        ("splice", CASES / "splice_matrix.cpp", ["cx/native_char_string.hpp"]),
        ("containers", CASES / "containers.cpp", ["cx/native_vector.hpp", "cx/native_map.hpp"]),
        ("edges", CASES / "container_edges.cpp", ["cx/native_vector.hpp", "cx/native_map.hpp"]),
        ("map_emplace", CASES / "map_emplace.cpp", ["cx/native_map.hpp", "cx/native_char_string.hpp"]),
        ("lookup", CASES / "lookup.cpp", ["cx/native_functional.hpp", "cx/native_char_string.hpp"]),
    ):
        obj = check.compile_source(source, name, required=[check.order_header(h) for h in required])
        check.link_and_run(name, [obj])

    for source, message in (
        (CASES / "const_owner.cpp", "no viable function for the call"),
        (CASES / "const_range.cpp", "assignment to something that is not a modifiable lvalue"),
        (FIXTURES / "native_selected_functional/unsupported_pointer_order.cpp", "static assertion failed"),
    ):
        name = source.stem
        obj = check.work / (name + ".o")
        report = check.work / (name + ".diag.json")
        process = check.run(name, [*check.base, f"--diagnostic-facts={report}", "-c", source, "-o", obj], expected=1)
        diag = json.loads(report.read_text())
        require(message.encode() in process.stderr and not obj.exists() and not diag["accepted"] and diag["complete"] and
                diag["source"] == str(source) and diag["diagnostics"][0]["stage"] == "semantic" and
                diag["diagnostics"][0]["message"] == message,
                f"expected a semantic refusal for {source}")
        print(name, diag["diagnostics"][0]["message"])


if __name__ == "__main__":
    main()
