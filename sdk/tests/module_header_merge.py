#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check global-module class/typedef identity across textual header orders.

Only successful valid programs are linked and executed. Ill-formed ordinary
declaration controls are compile-only. Each profile and case owns its BMI cache.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, content):
    path.write_bytes(content.encode("utf-8"))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--cxc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--json", type=Path, required=True)
    ap.add_argument("--profiles", default="cpp23-strict,cpp29-strict,cpp23-legacy,cpp29-legacy")
    args = ap.parse_args()
    cxc = args.cxc.resolve(strict=True)
    sdk = cxc.parent.parent
    args.work.mkdir(parents=True)
    root = args.work.resolve()
    out = args.json.resolve()
    suffix = ".exe" if os.name == "nt" else ""
    frontends = list((sdk / "libexec/gcc").glob("*/*/cc1plus" + suffix))
    assert len(frontends) == 1
    pins = {str(p): digest(p) for p in [cxc, frontends[0], sdk / "share/cxc/sdk.json"]}
    env = {k: v for k, v in os.environ.items() if not k.startswith("CX_") and k not in
           ("CPATH", "CPLUS_INCLUDE_PATH", "C_INCLUDE_PATH", "LIBRARY_PATH",
            "COMPILER_PATH", "GCC_EXEC_PREFIX", "LD_PRELOAD")}
    env.update(PATH=str(sdk / "bin") + os.pathsep + env.get("PATH", ""),
               SOURCE_DATE_EPOCH="1797120000", TZ="UTC", LC_ALL="C", LANG="C", NO_COLOR="1")
    if os.name == "posix":
        env["LD_LIBRARY_PATH"] = str(sdk / "lib64")
    records = []
    groups = []
    crash = re.compile(r"internal compiler error|segmentation fault|access violation|"
                       r"please submit a full bug report|stack dump", re.I)

    def call(label, argv, folder, *, reject=False):
        started = time.monotonic()
        p = subprocess.run(list(map(str, argv)), cwd=folder, env=env,
                           capture_output=True, text=True, errors="replace", timeout=240)
        record = dict(label=label, argv=list(map(str, argv)), cwd=str(folder),
                      exitCode=p.returncode, stdout=p.stdout, stderr=p.stderr,
                      expectedRejection=reject, seconds=time.monotonic() - started)
        record["passed"] = (p.returncode == 1 if reject else p.returncode == 0) and not crash.search(p.stdout + p.stderr)
        if reject:
            record["passed"] = record["passed"] and bool(re.search(
                r"typedef-name|conflicts with import", p.stderr))
        records.append(record)
        return record["passed"]

    definitions = {
        "named": "struct State {int value;};",
        "same_name_typedef": "typedef struct State {int value;} State;",
        "extern_c_typedef": 'extern "C" {typedef struct State {int value;} State;}',
        "alias_chain": "typedef struct State {int value;} State; using Alias=State;",
        "anonymous_typedef": "typedef struct {int value;} State;",
        "union_typedef": "typedef union State {int value;} State;",
        "separate_union_typedef": "union State {int value;}; typedef union State State;",
    }
    same = ("template<class A,class B>inline constexpr bool same_type=false;\n"
            "template<class T>inline constexpr bool same_type<T,T> = true;\n")
    for profile in args.profiles.split(","):
        standard, mode = profile.split("-")
        assert standard in ("cpp23", "cpp29") and mode in ("strict", "legacy")
        flags = ["-std=c++" + standard[3:], "-fmodules", "-fcx-safety=" + mode, "-fdiagnostics-color=never"]
        if standard == "cpp29":
            flags += ["-freflection", "-fcontracts", "-fcontract-evaluation-semantic=enforce", "-fpattern-matching"]
        for name, definition in definitions.items():
            folder = root / profile / name
            folder.mkdir(parents=True)
            member = "Alias" if name == "alias_chain" else "State"
            write(folder / "types.hpp", "#ifndef MERGE_TYPES_HPP\n#define MERGE_TYPES_HPP\n"
                  "namespace merge_fixture {\n" + definition + "\nstruct Holder {" + member + " value;};\n}\n#endif\n")
            write(folder / "interface.cppm", 'module;\n#include "types.hpp"\nexport module merge_probe;\n'
                  "export namespace merge_fixture {using ::merge_fixture::Holder;}\n"
                  "export merge_fixture::Holder make_holder() noexcept {return {{7}};}\n")
            label = profile + "/" + name
            row = dict(profile=profile, case=name, flags=flags, outcomes={})
            producer = call(label + ":module", [cxc, *flags, "-c", "interface.cppm", "-o", "interface.o"], folder)
            row["moduleCompiled"] = producer
            if producer:
                runtime_check = "sizeof(h)>0?0:1" if "union" in name else "h.value.value==7?0:1"
                body = (same + "static_assert(same_type<decltype(make_holder()),merge_fixture::Holder>);\n"
                        "static_assert(same_type<decltype(merge_fixture::Holder{}.value),merge_fixture::State>);\n"
                        "int main(){auto h=make_holder();return " + runtime_check + ";}\n")
                for order, prefix in (
                    ("import_before", 'import merge_probe;\nstatic_assert(sizeof(merge_fixture::Holder)>0);\n#include "types.hpp"\n'),
                    ("include_before", '#include "types.hpp"\nimport merge_probe;\n')):
                    source = order + ".cpp"
                    write(folder / source, prefix + body)
                    accepted = call(label + ":" + order, [cxc, *flags, "-fsyntax-only", source], folder)
                    row["outcomes"][order] = accepted
                    if accepted:
                        exe = folder / (order + suffix)
                        linked = call(label + ":" + order + ":link", [cxc, *flags, source, "interface.o", "-o", exe], folder)
                        row["outcomes"][order + "Link"] = linked
                        if linked:
                            row["outcomes"][order + "Run"] = call(label + ":" + order + ":run", [exe], folder)
                # A module-only TU and a text-only TU exchange the exact same class.
                write(folder / "imported.cpp", "import merge_probe;\nmerge_fixture::Holder from_module() noexcept {return make_holder();}\n")
                write(folder / "textual.cpp", '#include "types.hpp"\nmerge_fixture::Holder from_module() noexcept;\n'
                      "int main(){auto h=from_module();return " + runtime_check + ";}\n")
                imported = call(label + ":cross-imported", [cxc, *flags, "-c", "imported.cpp", "-o", "imported.o"], folder)
                row["outcomes"]["crossImported"] = imported
                if imported:
                    exe = folder / ("cross" + suffix)
                    linked = call(label + ":cross-link", [cxc, *flags, "textual.cpp", "imported.o", "interface.o", "-o", exe], folder)
                    row["outcomes"]["crossLink"] = linked
                    if linked:
                        row["outcomes"]["crossRun"] = call(label + ":cross-run", [exe], folder)
            groups.append(row)
            print(label, "passed" if producer and all(row["outcomes"].values()) else "failed", flush=True)
        for name, before in (("string_view", ""), ("type_traits_string_view", "#include <type_traits>\n"),
                             ("expected_string_view", "#include <expected>\n")):
            folder = root / profile / name
            folder.mkdir(parents=True)
            write(folder / "types.hpp", "#ifndef MERGE_STD_TYPES_HPP\n#define MERGE_STD_TYPES_HPP\n" + before +
                  '#include <string_view>\nstruct ViewHolder {constexpr std::string_view text()const noexcept{return "valid";}};\n#endif\n')
            write(folder / "interface.cppm", 'module;\n#include "types.hpp"\nexport module merge_probe;\nexport using ::ViewHolder;\n')
            label = profile + "/" + name
            producer = call(label + ":module", [cxc, *flags, "-c", "interface.cppm", "-o", "interface.o"], folder)
            row = dict(profile=profile, case=name, moduleCompiled=producer, outcomes={})
            if producer:
                for order, prefix in (("import_before", 'import merge_probe;\n#include "types.hpp"\n'),
                                      ("include_before", '#include "types.hpp"\nimport merge_probe;\n')):
                    source = order + ".cpp"
                    write(folder / source, prefix + 'static_assert(ViewHolder{}.text()=="valid");\nint main(){return ViewHolder{}.text()=="valid"?0:1;}\n')
                    accepted = call(label + ":" + order, [cxc, *flags, "-fsyntax-only", source], folder)
                    row["outcomes"][order] = accepted
                    if accepted:
                        exe = folder / (order + suffix)
                        linked = call(label + ":" + order + ":link", [cxc, *flags, source, "interface.o", "-o", exe], folder)
                        row["outcomes"][order + "Link"] = linked
                        if linked:
                            row["outcomes"][order + "Run"] = call(label + ":" + order + ":run", [exe], folder)
            groups.append(row)
            print(label, "passed" if producer and all(row["outcomes"].values()) else "failed", flush=True)
        for name, definition, export, bad in (
            ("alias_int_conflict", "using Clash=int;", "export using ::Clash;", "struct Clash {int value;};"),
            ("alias_other_conflict", "struct Other {int value;}; using Clash=Other;", "export using ::Clash;", "struct Clash {int value;};"),
            ("named_module_owner", "", "export struct Owned {int value;};", "struct Owned {int value;};")):
            folder = root / profile / name
            folder.mkdir(parents=True)
            write(folder / "types.hpp", definition + "\n")
            write(folder / "interface.cppm", 'module;\n#include "types.hpp"\nexport module merge_probe;\n' + export + "\n")
            label = profile + "/" + name
            producer = call(label + ":module", [cxc, *flags, "-c", "interface.cppm", "-o", "interface.o"], folder)
            write(folder / "rejected.cpp", "import merge_probe;\n" + bad + "\n")
            rejected = producer and call(label + ":reject", [cxc, *flags, "-fsyntax-only", "rejected.cpp"], folder, reject=True)
            groups.append(dict(profile=profile, case=name, negative=True, moduleCompiled=producer, outcomes={"rejected": rejected}))
            print(label, "passed" if rejected else "failed", flush=True)
    assert pins == {p: digest(Path(p)) for p in pins}
    inventory = {str(p.relative_to(root)): digest(p) for p in sorted(root.rglob("*")) if p.is_file()}
    passed = sum(bool(r["passed"]) for r in records)
    report = dict(schema="cxc.module-header-merge.v1", platform=os.name, work=str(root),
                  toolPins=pins, inputAndProductInventory=inventory, groups=groups,
                  records=records, passed=passed, total=len(records),
                  ok=passed == len(records), toolInputsUnchanged=True,
                  scope="Native global-module identity and both textual-header orders, cross-TU ABI, constexpr and std headers. Rejected ordinary declaration controls compiled only.")
    out.write_bytes((json.dumps(report, indent=2) + "\n").encode())
    print(json.dumps(dict(passed=passed, total=len(records), ok=report["ok"], report=str(out))), flush=True)
    if not report["ok"]:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
