#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check imported inline-local statics and retain ordinary ODR linkage rules.

Only valid programs are executed. The ordinary duplicate-global control is
compiled and linked expecting rejection, and is never executed.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--json", required=True, type=Path)
    parser.add_argument("--profiles", default="cpp23,cpp29")
    args = parser.parse_args()
    cxc = args.cxc.resolve(strict=True)
    sdk = cxc.parent.parent
    args.work.mkdir(parents=True)
    root = args.work.resolve()
    suffix = ".exe" if os.name == "nt" else ""
    front = next((sdk / "libexec/gcc").glob("*/*/cc1plus" + suffix))
    pins = {str(p): digest(p) for p in [cxc, front, sdk / "share/cxc/sdk.json"]}
    env = {k: v for k, v in os.environ.items() if not k.startswith("CX_") and k not in
           ("CPATH", "CPLUS_INCLUDE_PATH", "C_INCLUDE_PATH", "LIBRARY_PATH",
            "COMPILER_PATH", "GCC_EXEC_PREFIX", "LD_PRELOAD")}
    env.update(PATH=str(cxc.parent) + os.pathsep + env.get("PATH", ""),
               SOURCE_DATE_EPOCH="1797120000", TZ="UTC", LC_ALL="C", LANG="C", NO_COLOR="1")
    if os.name == "posix":
        env["LD_LIBRARY_PATH"] = str(sdk / "lib64")
    records = []
    groups = []
    report = {"format": "cxc.module-local-static/1", "ok": False, "work": str(root),
              "toolPins": pins, "records": records, "groups": groups}
    crash = re.compile(r"internal compiler error|segmentation fault|access violation|"
                       r"please submit a full bug report|stack dump", re.I)

    def save():
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    def call(label, argv, folder, *, reject=False):
        result = subprocess.run(list(map(str, argv)), cwd=folder, env=env,
                                capture_output=True, text=True, errors="replace", timeout=120)
        passed = result.returncode == (1 if reject else 0)
        passed = passed and not crash.search(result.stdout + result.stderr)
        if reject:
            passed = passed and bool(re.search(r"multiple definition|already defined|duplicate symbol",
                                               result.stderr, re.I))
        records.append({"label": label, "argv": list(map(str, argv)), "cwd": str(folder),
                        "exitCode": result.returncode, "stdout": result.stdout,
                        "stderr": result.stderr, "expectedRejection": reject, "passed": bool(passed)})
        save()
        return bool(passed)

    for profile in args.profiles.split(","):
        assert profile in ("cpp23", "cpp29")
        common = ["-std=c++" + profile[3:], "-fmodules", "-fdiagnostics-color=never"]
        if profile == "cpp29":
            common += ["-freflection", "-fcontracts", "-fcontract-evaluation-semantic=enforce",
                       "-fpattern-matching"]
        for case in ("variant", "nonvague-local", "duplicate-global"):
            folder = root / profile / case
            folder.mkdir(parents=True)
            flags = common + ["-fcx-safety=legacy" if case == "nonvague-local" else "-fcx-safety=strict"]
            sources = {}
            if case == "variant":
                sources["probe.cppm"] = (
                    "module;\n#include <variant>\nexport module probe;\n"
                    "export using Variant = std::variant<int,double>;\n"
                    "export int pick(const Variant& value) { return std::get<int>(value); }\n"
                    "export template<class T> T read(const Variant& value) { return std::get<T>(value); }\n")
                sources["main.cpp"] = (
                    "import probe;\nint main() { Variant value{42}; "
                    "return pick(value) == read<int>(value) ? 0 : 1; }\n")
            elif case == "nonvague-local":
                sources["local.hpp"] = (
                    "#pragma once\nstatic int& local_ref() { static int value=17; return value; }\n")
                sources["probe.cppm"] = (
                    'module;\n#include "local.hpp"\nexport module probe;\n'
                    "export int* module_address() { return &local_ref(); }\n")
                sources["main.cpp"] = (
                    '#include "local.hpp"\nimport probe;\n'
                    "int main() { auto own=&local_ref(); auto other=module_address(); "
                    "return own!=other && own==&local_ref() && other==module_address() && "
                    "*own==17 && *other==17 ? 0 : 1; }\n")
            else:
                sources["left.cpp"] = (
                    "extern const int actual_conflict=7;\n"
                    "int main() { return actual_conflict==7 ? 0 : 1; }\n")
                sources["right.cpp"] = "extern const int actual_conflict=8;\n"
            for name, body in sources.items():
                (folder / name).write_text(body, encoding="utf-8")
            row = {"profile": profile, "case": case, "sources": {
                name: {"text": body, "sha256": digest(folder / name)} for name, body in sources.items()},
                "flags": flags, "passed": False}
            groups.append(row)
            objects = []
            accepted = True
            for name in sources:
                if Path(name).suffix not in (".cppm", ".cpp"):
                    continue
                obj = Path(name).stem + ".o"
                if not call(profile + "/" + case + ":" + name,
                            [cxc, *flags, "-x", "c++", "-c", name, "-o", obj], folder):
                    accepted = False
                    break
                objects.append(obj)
            if accepted:
                exe = folder / ("program" + suffix)
                accepted = call(profile + "/" + case + ":link", [cxc, *objects, "-o", exe],
                                folder, reject=case == "duplicate-global")
                if accepted and case != "duplicate-global":
                    accepted = call(profile + "/" + case + ":run", [exe], folder)
            row["passed"] = accepted
            print(profile, case, "passed" if accepted else "failed", flush=True)
            save()
    report["inputsUnchanged"] = all(digest(Path(p)) == h for p, h in pins.items())
    report["ok"] = all(g["passed"] for g in groups) and report["inputsUnchanged"]
    save()
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
