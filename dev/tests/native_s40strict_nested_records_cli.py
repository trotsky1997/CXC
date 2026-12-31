#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the actual target-model record declarations and their structural limits."""
import argparse
import json
from pathlib import Path
from native_s40_check import NativeCheck, ROOT, require


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxc", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    args = p.parse_args()
    c = NativeCheck(args.cxc, args.directory, edition=29)
    c.base += ["-nostdinc", "-nostdinc++"]
    head = '#include "target_model_records.h"\n'
    end = "\nint main(){return 42;}\n"
    text = (ROOT / "dev/src/target_model.h").read_text()
    real = (head + text[text.index("namespace target_model {"):text.index("inline WasmFunctionAttribute")] +
            text[text.index("struct Description"):text.index("constexpr bool is_wasm")] + "}\n")
    require("DataLayout layout;" in real, "production record extraction changed")

    def run(name, src, metrics=None):
        path = c.work / (name + ".cpp")
        path.write_text(src)
        report = path.with_suffix(".jsonl")
        obj = path.with_suffix(".obj")
        if not metrics:
            c.compile_source(path, name + "-ordinary", course_object=True)
        c.run(name, [*c.base, "--strict", f"--safety-report={report}", "-c", path, "-o", obj],
              expected=int(not metrics))
        rows = [json.loads(x) for x in report.read_bytes().splitlines()]
        s = rows[-1]
        if not metrics:
            require(not obj.exists() and not s["accepted"] and any(r.get("code") == "CXN0001" for r in rows), name)
            return
        keys = "DeclarationChecks FieldChecks Bytes EmbeddedFields EmbeddedBytes".split()
        require(tuple(s["inertRecord" + k] for k in keys) == metrics, name)
        require(s["accepted"] and s["functions"] == s["machineFunctions"] == 1 and
                s["objectMemoryRegions"] == s["objectLayoutChecks"] == s["objectLifetimeChecks"] == 0, name)
        c.link_and_run(name + "-exec", [obj])

    run("target", real + end, (4, 22, 27, 1, 6))
    run("composition", real + """
    namespace target_model {struct Full { CxxAbi abi; ByteOrder byte; Description desc; };}
    """ + end, (5, 25, 43, 3, 21))
    cases = {
        "mut": "mutable DataLayout layout;",
        "hidden": "private: DataLayout layout;",
        "volatile": "volatile DataLayout layout;",
        "padding": "alignas(8) DataLayout layout;",
        "ctor": "DataLayout layout{};",
        "array": "DataLayout layout[2];",
        "pointer": "DataLayout* layout;",
        "overlap": "[[no_unique_address]] DataLayout layout;",
    }
    for name, bad in cases.items():
        run(name, real.replace("DataLayout layout;", bad) + end)
    run("foreign", real + "struct Foreign{target_model::DataLayout d;};" + end)
    for name, use in (
        ("create", "target_model::Description d{};return 42;"),
        ("read", "target_model::Description d{};return d.layout.pointer_bytes;"),
    ):
        run(name, real + "int main(){" + use + "}\n")
    run("return", real + "target_model::Description f(){return {};}\n" + end)
    print("Strict nested records passed 2 executions and", len(cases) + 4, "refusals")


if __name__ == "__main__":
    main()
