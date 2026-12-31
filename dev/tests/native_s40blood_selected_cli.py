#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Additional S40blood SDK, diagnostics and parser checks on a verified second generation."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

from native_s40_check import NativeCheck, ROOT, require
from native_s40_n2_products_cli import digest, installed_driver, read_record


# Successful compiles, compiler rejections, links, target runs (including traps).
# The original S40 product suites are intentionally separate.
SUITES = {
    "s40_any": (7, 2, 5, 5),
    "s40_coroutine_promise": (1, 1, 1, 1),
    "s40_counted_iterator": (1, 1, 1, 5),
    "s40_gpui_owners": (2, 0, 2, 2),
    "s40_stream_exceptions": (1, 0, 1, 1),
    "s40_x87_string": (2, 2, 2, 2),
    "s40blood_module_aliases": (3, 3, 1, 1),
    "s40blood_module_builtins": (2, 1, 1, 2),
    "s40blood_module_replay": (3, 5, 1, 1),
    "s40blood_library": (7, 3, 7, 7),
    "s40blood_borrow_facts": (4, 0, 2, 2),
    "s40blood_borrow_owners": (3, 0, 1, 1),
    "s40blood_borrow_values": (4, 0, 2, 2),
    "s40blood_declarations": (16, 1, 5, 5),
    "s40blood_definition_facts": (23, 1, 13, 13),
}
TESTS = ROOT / "dev/tests"
UNIT = TESTS / "native_p1689_imported_types_unit.cpp"
LITERALS = TESTS / "native_s40blood_literal_positions_unit.cpp"
POSITION_SUITES = (
    "s40blood_module_aliases", "s40blood_module_builtins", "s40blood_module_replay",
    "s40blood_borrow_facts", "s40blood_borrow_owners", "s40blood_borrow_values",
)
FRONTEND_UNITS = {
    "p1689": ("proposal", UNIT),
    "literal_positions": ("literal_positions", LITERALS),
}
COUNTS = ("compiled", "rejected", "linked", "executed")
SPECIAL_EXITS = {
    "s40_any": {0: 1, 42: 3, 134: 1},
    "s40_counted_iterator": {42: 1, 132: 4},
    "s40blood_module_builtins": {42: 1, 132: 1},
    "s40blood_declarations": {42: 3, 43: 1, 46: 1},
    "s40blood_definition_facts": {41: 5, 42: 7, 46: 1},
    "proposal": {0: 1},
    "literal_positions": {0: 1},
}


def emit(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n")


def frontend_objects(receipt):
    # Link only the actual parser and its providers. Do not take the compiler's entry
    # point or rebuild the compiler with a host toolchain. Preserve receipt link order.
    groups = {
        "support": "unicode/utf8 unicode/identifier memory/arena memory/compiler_heap",
        "preprocess": """source/source_buffer source/tu_dependency_facts source/translation_reader
            lexer/char_classes lexer/pp_lexer lexer/pp_lexer_literals lexer/pp_lexer_punctuators
            expr/pp_arithmetic expr/controlling_expression preprocessor_names source/include_trace source/source_files
            source/source_stack macro/hide_sets macro/macro_definition macro/feature_probes
            macro/macro_expander preprocessor preprocessor_directives resource_embedding""",
        "gpu_compile": """stages stages_cpu native_lexical_hints horizontal_whitespace_runs
            physical_decimal_runs simple_quoted_runs line_splice_columns native_identifier_run_lookup
            native_identifier_runs_cpu native_comment_boundaries_cpu lexical_state_columns""",
        "types": "fundamental_type",
        "lex": """gnu_builtins token_kind ud_suffix number_literal interchange_float text_literal
            identifier_table string_concatenation post_tokenizer""",
        "syntax": """parse_token_stream name_scopes parser_state parser parser_names parser_declarators
            parser_c_functions parser_specifiers parser_declarations parser_statements parser_expressions
            parser_c_expressions parser_constraints generic_parameters syntax_unit module_probe""",
        "driver": "native_cpp2_source_map",
    }
    wanted = {f"{group}/{item}" for group, names in groups.items() for item in names.split()}
    generation = receipt["generation2"]
    objects = []
    for action in generation["actions"]:
        key = action["id"]
        if key not in wanted:
            continue
        obj = Path(action["object"])
        require(action["accepted"] and action["argv"][0] == generation["producer"] and
                str(obj) in generation["link"]["argv"] and
                action["objectSha256"] == digest(obj) and action["objectBytes"] == obj.stat().st_size and
                action["sourceSha256"] == digest(ROOT / "dev/src" / (key + ".cpp")), key)
        objects.append(obj)
    require(len(objects) == len(wanted) == 61, "missing frontend providers")
    return objects


def suite_args(a, name):
    script = TESTS / ("native_" + name + "_cli.py")
    cmd = [sys.executable, "-B", str(script), "--compiler", str(a.compiler),
           "--directory", str(a.directory / "raw" / name)]
    if a.runner:
        cmd += ["--runner", str(a.runner)]
    if name == "s40_any":
        cmd += ["--installed"]
    if name == "s40_gpui_owners":
        cmd += ["--libm", str(a.libm), "--libc", str(a.libc)]
    return cmd


def collect(a, providers):
    raw = a.directory / "raw"
    a.directory.mkdir(parents=True, exist_ok=False)
    raw.mkdir()
    compiler_hash = digest(a.compiler)
    for name in a.suites:
        cmd = suite_args(a, name)
        started = time.monotonic_ns()
        with (raw / (name + ".stdout")).open("wb") as out, (raw / (name + ".stderr")).open("wb") as err:
            proc = subprocess.run(cmd, stdout=out, stderr=err, timeout=420)
        emit(raw / (name + ".record.json"), {"argv": cmd, "rc": proc.returncode,
             "elapsedNs": time.monotonic_ns() - started, "compilerSha256": compiler_hash})
        print(name, proc.returncode, flush=True)
        require(proc.returncode == 0, f"failed {name}, see {raw}/{name}.stderr")
    for name in a.units:
        folder, original = FRONTEND_UNITS[name]
        check = NativeCheck(a.compiler, a.directory / folder, a.runner, edition=29)
        check.base += ["-nostdinc", "-nostdinc++", "-UNDEBUG"]
        source = check.work / "observed.cpp"
        source.write_bytes(original.read_bytes())
        obj = check.compile_source(source, course_object=True)
        check.link_and_run("sample", [obj, *providers], expected=0)
        print(name, 0, flush=True)


def option(argv, name):
    value, = [arg[len(name) + 1:] for arg in argv if arg.startswith(name + "=")]
    return Path(value)


def inspect(a, folder, expected):
    counts = Counter()
    statuses = Counter()
    artifacts = hashlib.sha256()
    runner = [str(a.runner)] if a.runner else []
    images = set()
    runs = set()
    for path in sorted(folder.rglob("*")):
        if not path.is_file():
            continue
        artifacts.update(json.dumps([str(path.relative_to(folder)), digest(path)]).encode())
        if path.suffix != ".json":
            continue
        row = read_record(path)
        if "schema" in row:
            continue
        if folder.name == "s40blood_module_builtins" and path.name == "failure.json":
            require(row["rc"] in (-4, 132) and "assertion failed: argc == 1" in row["stderr"], path)
            counts["executed"] += 1
            statuses[row["rc"]] += 1
            continue
        argv, rc = row["argv"], row["rc"]
        require(argv[:len(runner)] == runner, path)
        argv = argv[len(runner):]
        if argv[0].endswith(".app"):
            runs.add(argv[0])
            counts["executed"] += 1
            statuses[rc] += 1
            continue
        require(argv[0] == str(a.compiler) and "--backend=native" in argv and
                option(argv, "--sysroot") == a.compiler.parent.parent / "sysroot", path)
        output = Path(argv[argv.index("-o") + 1])
        require(output.is_relative_to(folder), output)
        if "-c" in argv:
            diag = read_record(option(argv, "--diagnostic-facts"))
            require(rc in (0, 1) and diag["complete"] and diag["accepted"] is (rc == 0) and
                    bool(diag["diagnosticCount"]) == bool(rc), path)
            if rc:
                counts["rejected"] += 1
            else:
                deps = read_record(option(argv, "--dependency-facts"))
                require(deps["accepted"] and deps["complete"] and deps["object"] == str(output) and
                        deps["safety"] == "ordinary-native" and deps["objectBytes"] == output.stat().st_size,
                        path)
                counts["compiled"] += 1
        else:
            proof = read_record(Path(argv[argv.index("--link-facts") + 1]))["proof"]
            require(rc == 0 and proof["accepted"] and proof["linker"] == "cxclinker" and
                    proof["validatedInputs"] and proof["validatedImage"] and
                    proof["executableBytes"] == output.stat().st_size, path)
            counts["linked"] += 1
            images.add(str(output))
    require(images == runs and tuple(counts[key] for key in COUNTS) == expected, (folder, counts, images ^ runs))
    normalized = Counter()
    for code, number in statuses.items():
        normalized[128 - code if code < 0 else code] += number
    require(normalized == SPECIAL_EXITS.get(folder.name, {42: expected[-1]}), (folder, statuses))
    return {"artifactsSha256": artifacts.hexdigest(), "runs": {str(k): v for k, v in statuses.items()},
            **{key: counts[key] for key in COUNTS}}


def verify(a, providers):
    suites = {}
    raw = a.directory / "raw"
    compiler_hash = digest(a.compiler)
    if "s40_gpui_owners" in a.suites:
        math = read_record(raw / "s40_gpui_owners/math.proof.json")["proof"]
        require(math["sharedReadback"] and
                {lib["path"]: lib["sha256"] for lib in math["sharedLibraries"]} ==
                {str(path): digest(path) for path in (a.libm, a.libc)}, "shared math providers changed")
    for name in a.suites:
        record = read_record(raw / (name + ".record.json"))
        argv = list(record["argv"])
        for i in (2, 6):
            argv[i] = str((a.directory / argv[i]).resolve())
        require(record["rc"] == 0 and record["compilerSha256"] == compiler_hash and
                argv[1:] == suite_args(a, name)[1:], name)
        row = inspect(a, raw / name, SUITES[name])
        row.update(scriptSha256=digest(argv[2]), stdoutSha256=digest(raw / (name + ".stdout")),
                   stderrSha256=digest(raw / (name + ".stderr")), elapsedNs=record["elapsedNs"])
        suites[name] = row
    for name in a.units:
        folder, original = FRONTEND_UNITS[name]
        unit = a.directory / folder
        source = unit / "observed.cpp"
        compile_args = read_record(unit / "observed.json")["argv"]
        require(digest(original) == digest(source) and "-UNDEBUG" in compile_args and
                compile_args[compile_args.index("-c") + 1] == str(source) and
                read_record(unit / "sample-run.json")["rc"] == 0, f"unverified {name} execution")
        link = read_record(unit / "sample-link.json")["argv"]
        require(link[link.index("--link-facts") + 2:link.index("-o")] ==
                [str(unit / "observed.obj"), *map(str, providers)], f"unexpected {name} provider inputs")
        suites[name] = inspect(a, unit, (1, 0, 1, 1))
    result = {"compilerSha256": compiler_hash,
            "helpers": {name: digest(TESTS / name) for name in
                        ("native_s40_check.py", "native_s40_n2_products_cli.py")},
            "receiptSha256": digest(a.receipt), "providers": len(providers),
            "suites": suites, "totals": {k: sum(s[k] for s in suites.values()) for k in COUNTS}}
    if a.legacy:
        return dict(result, schema="cxc.s40blood-selected.v1", unitSha256=digest(UNIT))
    return dict(result, schema="cxc.s40blood-selected.v2", scope=a.scope,
                unitSha256={name: digest(FRONTEND_UNITS[name][1]) for name in a.units})


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("receipt", "directory", "libm", "libc"):
        p.add_argument("--" + name, type=Path, required=name in ("receipt", "directory"))
    p.add_argument("--runner", type=Path)
    p.add_argument("--verify-only", action="store_true")
    p.add_argument("--scope", choices=("full", "literal-positions"),
                   help="collect all suites by default, or only the literal-position change and its consumers")
    a = p.parse_args()
    for field in ("receipt", "directory", "libm", "libc", "runner"):
        if getattr(a, field):
            setattr(a, field, getattr(a, field).resolve())
    summary = a.directory / "selected.json"
    # Legacy archives may only be verified. An explicit v2 scope never accepts
    # the legacy set, which predates the literal position unit.
    recorded = read_record(summary) if a.verify_only else {}
    a.legacy = recorded.get("schema") == "cxc.s40blood-selected.v1"
    if a.legacy:
        require(a.scope is None and not (a.directory / "literal_positions").exists(), "wrong legacy scope")
    a.scope = a.scope or "full"
    if a.verify_only and not a.legacy:
        require(recorded.get("schema") == "cxc.s40blood-selected.v2" and recorded.get("scope") == a.scope,
                "selected scope differs from the requested test set")
    a.suites = POSITION_SUITES if a.scope == "literal-positions" else tuple(SUITES)
    a.units = ("literal_positions",) if a.scope == "literal-positions" else tuple(FRONTEND_UNITS)
    if a.legacy:
        a.units = ("p1689",)
    if "s40_gpui_owners" in a.suites and not (a.libm and a.libc):
        p.error("full suite requires --libm and --libc")
    receipt = read_record(a.receipt)
    a.compiler, _ = installed_driver(a.receipt)
    providers = frontend_objects(receipt)
    if not a.verify_only:
        collect(a, providers)
    result = verify(a, providers)
    if a.verify_only:
        require(recorded == result, "selected evidence changed")
    else:
        emit(summary, result)
    print("legacy-v1" if a.legacy else a.scope, result["totals"])


if __name__ == "__main__":
    main()
