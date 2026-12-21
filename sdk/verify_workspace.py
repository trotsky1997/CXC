#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare the authoritative CX engine manifest with the legacy cppgm course source set."""
import difflib
import runpy
from pathlib import Path
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parents[1]


def main():
    data = tomllib.loads((ROOT / "cx.toml").read_text(encoding="utf-8"))
    assert data["policy"] == {"default-cpp": 29, "allowed-cpp": [29]}
    members = data["workspace"]["members"]
    units = runpy.run_path(str(ROOT / "sdk/runtime_sources.py"))["sources"]()
    assert set(members) == {"libcxc", "cxclinker", "cxc", "cxc-native", "cxc-cpp2", *units}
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
    assert files["cxc-cpp2"] == ["sdk/frontends/cpp2/source/cppfront.cpp"]
    runpy.run_path(str(ROOT / "sdk/cpp2_component.py"))["sources"]()
    assert all(files[key] == value for key, value in units.items())
    headers = ROOT / "sdk/runtime/include/cx"
    modules = {"runtime", "testing", "net", "http", "async", "process", "json"}
    assert {p.stem for p in headers.glob("*.cppm")} == modules | {"std"}
    assert "export module std;" in (headers / "std.cppm").read_text(encoding="utf-8")
    for header in ("std.hpp", "memory.hpp", "string.hpp", "vector.hpp", "ranges.hpp", "decimal.hpp", "print.hpp",
                   "thread.hpp", "mutex.hpp", "condition_state.hpp", "condition_variable.hpp",
                   "latch.hpp", "barrier.hpp"):
        assert (headers / header).is_file()
    interface = ROOT / "sdk/libstdcxx/cxlib"
    assert {p.name for p in interface.iterdir()} == {"memory", "vector", "string", "format", "print", "charconv",
                                                        "thread", "mutex", "condition_variable", "latch",
                                                        "barrier", "cstdlib"}
    for name in modules:
        assert f"export module cx.{name};" in (headers / (name + ".cppm")).read_text(encoding="utf-8")
        assert (headers / (("freestanding" if name == "runtime" else name) + ".hpp")).is_file()
    goal = "inputs:\n\t@printf '%s\\n' $(CXC_NATIVE_SOURCE_IDS)\n"
    result = subprocess.run(["make", "--no-print-directory", "-s", "-f", "frontend_source_sets.mk",
                             "-f", "-", "inputs"], cwd=ROOT / "dev", text=True, input=goal,
                            capture_output=True, check=True)
    expected = ["dev/cppgm.cpp"] + ["dev/src/" + n + ".cpp" for n in result.stdout.splitlines()]
    actual = files["libcxc"] + files["cxclinker"]
    if sorted(actual) != sorted(expected):
        raise SystemExit("\n".join(difflib.unified_diff(sorted(expected), sorted(actual), "cppgm", "CX")))
    print(f"{sum(map(len, files.values()))} C++29 units, {len(members)} CX targets")


if __name__ == "__main__":
    main()
