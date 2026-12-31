#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise a private function body that is part of the imported public semantics."""
import argparse
import json

from native_s40_check import NativeCheck, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--runner")
    parser.add_argument("--directory", required=True)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    work = check.work
    provider = work / "sample.cppm"
    client = work / "use.cpp"
    client.write_text("import sample;\nint main() { return api::answer(); }\n")
    snapshots = []
    for value in (41, 42):
        stem = str(value)
        provider.write_text("""export module sample;
extern "C++" { namespace api { constexpr int hidden() { return VALUE; } } }
export extern "C++" { namespace api { constexpr int answer() { return hidden(); } } }
""".replace("VALUE", stem))
        if snapshots:
            # A stale source-backed BMI must fail before any consumer can be published.
            stale = work / "stale.o"
            report = work / "stale.module.json"
            result = check.run("stale", [*check.base, "--module-ordinary",
                                         f"--module-import=sample={work / '41.bmi'}",
                                         f"--module-import-facts={report}", "-c", client, "-o", stale],
                               expected=1)
            require(b"source differs from its typed interface" in result.stderr and
                    not stale.exists() and not report.exists(), "stale private body accepted")
        bmi = work / (stem + ".bmi")
        facts = work / (stem + ".module.json")
        flags = ["--module-ordinary", "--module-provider=sample", f"--module-bmi={bmi}",
                 f"--module-facts={facts}"]
        pobj = check.compile_source(provider, "sample" + stem, flags=flags)
        receipt = json.loads(facts.read_text())
        exports = receipt["exports"]
        require([e["name"] for e in exports] == ["api::answer"], exports)
        report = work / (stem + ".imports.json")
        flags = ["--module-ordinary", f"--module-import=sample={bmi}", f"--module-import-facts={report}"]
        obj = check.compile_source(client, "use" + stem, flags=flags, external_inputs=[provider, bmi])
        check.link_and_run("linked" + stem, [pobj, obj], expected=value)
        snapshots.append((exports, pobj.read_bytes(), bmi.read_bytes(), obj.read_bytes()))
    before, after = snapshots
    require(before[:2] == after[:2], "the export list or provider object changed")
    require(before[2] != after[2] and before[3] != after[3], "stale private body reused")


if __name__ == "__main__":
    main()
