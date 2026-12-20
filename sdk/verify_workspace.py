#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare the authoritative CX engine manifest with the legacy cppgm course source set."""
import difflib
from pathlib import Path
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parents[1]


def main():
    data = tomllib.loads((ROOT / "cx.toml").read_text(encoding="utf-8"))
    assert data["policy"] == {"default-cpp": 29, "allowed-cpp": [29]}
    members = data["workspace"]["members"]
    assert set(members) == {"engine", "cxc", "cxc-native", "runtime"}
    files = {}
    for key, folder in members.items():
        config = tomllib.loads((ROOT / folder / "cx.toml").read_text(encoding="utf-8"))
        assert config["toolchain"] == {"compiler": "cxc", "channel": "preview"}
        assert config["package"]["cpp"] == 29 and config["native"]["modules"]
        assert config["requires"]["reflection"] and config["requires"]["contracts"]
        assert {"P2688R7", "P2841R7", "P2996R13", "P3097R3"} <= set(config["requires"]["proposals"])
        files[key] = config["native"]["sources"]
        assert len(files[key]) == len(set(files[key])) > 0
        for name in files[key]:
            assert (ROOT / name).resolve(strict=True).is_relative_to(ROOT)
    assert files["cxc"] == files["cxc-native"] == ["dev/cxc.cpp"]
    assert files["runtime"] == ["sdk/runtime/memory.cpp"]
    goal = "inputs:\n\t@printf '%s\\n' $(CXC_NATIVE_SOURCE_IDS)\n"
    result = subprocess.run(["make", "--no-print-directory", "-s", "-f", "frontend_source_sets.mk",
                             "-f", "-", "inputs"], cwd=ROOT / "dev", text=True, input=goal,
                            capture_output=True, check=True)
    expected = ["dev/cppgm.cpp"] + ["dev/src/" + n + ".cpp" for n in result.stdout.splitlines()]
    if files["engine"] != expected:
        raise SystemExit("\n".join(difflib.unified_diff(expected, files["engine"], "cppgm", "CX")))
    print(f"{sum(map(len, files.values()))} C++29 units, {len(members)} CX targets")


if __name__ == "__main__":
    main()
