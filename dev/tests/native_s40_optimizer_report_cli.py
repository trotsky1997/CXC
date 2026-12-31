#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the optimizer's real private helpers, including fatal output and process status."""
import argparse
import json
import re
import subprocess
from pathlib import Path

from native_s40_check import NativeCheck, require


ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "dev/src"
MAIN = ROOT / "dev/tests/fixtures/native_optimizer_report/main.cpp"
FIELDS = """functions instructions_in instructions_out blocks_in blocks_out folded propagated reused
dead branches_folded blocks_removed blocks_merged slots_promoted phis_inserted calls_inlined
calls_forwarded inlined_instructions functions_pruned loads_reused stores_removed loops_removed
loops_unrolled bit_recurrences_folded bit_table_bytes invariants_hoisted stores_sunk loops_vectorized
loops_interchanged loops_unswitched counters_shifted counters_widened multiplies_reduced
tail_calls_removed math_calls_shared specialized calls_speculated""".split()
VALUES = [1, 2**64 - 1, 2**32, *range(4, 37)]
TIMES = "0 -0 1e-05 0.0001 123456 123456 1e+06 4.94066e-324 1.79769e+308".split()
PREFIX = "pa33_opt_stats" + "".join(f" {k}={v}" for k, v in zip(FIELDS, VALUES, strict=True))
EXPECTED = "".join(f"{PREFIX} optimize_ms={t}\n" for t in TIMES).encode()
ERRORS = (
    "lowiropt verify: unlinked definition used after promote_slots in @a%b\n"
    "lowiropt verify: invalid after cleanup_cfg in @f: broken: α\n"
    "lowiropt verify: stale block map or use counts after remove_dead_code in @x\n"
    "lowiropt verify: stale EH reading after fold in @y\n"
).encode()


def undefined_functions(obj):
    table = subprocess.check_output(["readelf", "-Ws", obj], text=True)
    return set(re.findall(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+UND\s+(\S+)$", table, re.M))


def check_optimizer(check, required):
    callback = "_ZNK3opt10SimplifierclEj"
    header = SRC / "opt/simplifier.h"
    optimizer = check.compile_source(SRC / "opt/optimizer.cpp", required=required + [header],
        symbols=[callback, "_ZN3opt22inline_source_requiredERN5lowir7ProgramE",
                 "_ZN3opt16optimize_programERN5lowir7ProgramERKNS_16OptimizerOptionsEPNS_14OptimizerStatsE",
                 "_ZN3opt14describe_statsERKNS_14OptimizerStatsE", "_ZN3opt18parse_inline_limitERKSsRNS_12InlineLimitsE"])
    demands = {name for name in undefined_functions(optimizer) if "Simplifier" in name}
    providers = {"inliner": ("run_inline_wave", "run_source_inline_wave"),
                 "interprocedural": ("specialize_arguments",),
                 "private_allocations": ("elide_private_allocations",),
                 "private_snapshots": ("scalarize_private_snapshots",),
                 "query_groups": ("share_query_misses",)}
    for owner, functions in providers.items():
        symbols = []
        for role in functions:
            matches = {name for name in demands if name.startswith(f"_ZN3opt{len(role)}{role}E")}
            require(len(matches) == 1, f"missing or ambiguous optimizer call to {role}")
            symbols.extend(matches)
            demands -= matches
        obj = check.compile_source(SRC / f"opt/{owner}.cpp", required=[header], symbols=symbols)
        require(callback in undefined_functions(obj), f"{owner} does not invoke the shared simplifier")
    require(not demands, f"unmatched simplifier consumers: {demands}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--entry", action="store_true", help="also compile the optimizer and check both directions of all simplifier calls")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner)
    required = [SRC / f"opt/{name}.h" for name in ("optimizer", "optimizer_report", "optimizer_analysis")]
    required += [SRC / f"support/{name}.h" for name in ("phase_clock", "phase_duration_text", "cppgm_counted_io",
                                                        "byte_output")]
    required.append(ROOT / "sdk/runtime/include/cx/decimal_digits_core.hpp")
    for name in ("on", "off"):
        flags = ["-DCPPGM_TELEMETRY_ENABLED=0"] if name == "off" else []
        obj = check.compile_source(MAIN, name=name, required=required, flags=flags)
        deps = json.loads((check.work / (name + ".deps.json")).read_text())
        require(not {"chrono", "sstream"} & {Path(r["path"]).name for r in deps["inputs"]}, "hosted headers")
        image = check.work / (name + ".app")
        facts = check.work / (name + ".proof.json")
        check.run(name + "-link", [*check.base, "--linker=cxclinker", "--link-facts", facts, obj, "-o", image])
        proof = json.loads(facts.read_text())["proof"]
        require(proof["accepted"] and proof["validatedImage"] and proof["validatedInputs"] and
                proof["target"] == "linux-x86_64" and proof["linker"] == "cxclinker" and
                proof["sdkSysroot"] == str(check.sysroot) and proof["executableBytes"] == image.stat().st_size,
                "invalid link proof")
        normal = check.run(name + "-stats", [image], expected=42)
        require(not normal.stderr and normal.stdout == (EXPECTED if name == "on" else b""), "statistics changed")
        fatal = check.run(name + "-verify", [image, "fatal"], expected=3)
        require(not fatal.stdout and fatal.stderr == ERRORS, "verification diagnostics changed")
        print(name, image.stat().st_size, "bytes, exact stats and verify output")
    if args.entry:
        check_optimizer(check, required)


if __name__ == "__main__":
    main()
