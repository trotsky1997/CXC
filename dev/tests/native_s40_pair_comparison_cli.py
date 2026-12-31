#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise Native equality and lexicographic ordering, including real path identity keys."""
import json
from pathlib import Path

from native_s40_check import ROOT, require
from native_s40_strict_check import StrictCheck


def main():
    check = StrictCheck(__doc__)
    fixture = ROOT / "dev/tests/fixtures/native_s40_pair_comparison"
    for name in (("ordinary", "set") if check.sysroot else ("ordinary",)):
        src = (fixture / (name + ".cpp")).resolve(strict=True)
        obj = check.work / (name + ".o")
        facts = check.work / (name + ".deps.json")
        project = {ROOT / "dev/src/support/path_identity.h"} if name == "set" else set()
        includes = ["-I", ROOT / "dev/src"] if project else []
        check.run(name, [*check.base, *includes, f"--dependency-facts={facts}", "-c", src, "-o", obj], 0)
        deps = json.loads(facts.read_text())
        inputs = {Path(i["path"]).resolve(strict=True) for i in deps["inputs"]}
        require(deps["accepted"] and deps["complete"] and deps["safety"] == "ordinary-native"
                and deps["target"] == "linux-x64" and deps["cxxEdition"] == 29
                and deps["objectBytes"] == obj.stat().st_size and deps["source"] == str(src)
                and deps["object"] == str(obj) and {src, check.headers / "cx/utility_core.hpp", *project} <= inputs, name)
        if check.sysroot:
            require(all(p.is_relative_to(check.sysroot) for p in inputs - {src, *project}), "SDK header override")
            if project:
                memory = check.sysroot / "usr/lib/cxc/freestanding-memory/include"
                require({memory / "set", memory / "cx/native_set.hpp"} <= inputs, "actual set implementation")
        check.link_and_run(name, obj)
        print(f"Native pair comparison {name} returned 42")


if __name__ == "__main__":
    main()
