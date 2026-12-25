#!/usr/bin/env python3
"""Observe ordinary native diagnostic location, message bytes, and object creation."""
import argparse
import json
import pathlib
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument("--compiler", required=True, type=pathlib.Path)
cxc = p.parse_args().compiler.resolve()
with tempfile.TemporaryDirectory() as t:
    root = pathlib.Path(t)
    for name, expr, message, expected in (
        ("positive", "true", '"good"', None),
        ("plain", "false", '"first " "second"', "first second"),
        ("control", "false", '"one\\nline"', r"one\x0aline"),
        ("unicode", "false", '"温度"', "温度"),
        ("empty", "false", '""', "static assertion failed"),
    ):
        src, obj = root / (name + ".cpp"), root / (name + ".o")
        src.write_text(f"// source location matters\nstatic_assert({expr}, {message});\nint work() {{ return 0; }}\n")
        for structured in (False, True):
            obj.unlink(missing_ok=True)
            r = subprocess.run([str(cxc), "--backend=native", "-std=gnu++23", "-c", str(src), "-o", str(obj), *(["--json"] if structured else [])], text=True, capture_output=True)
            combined = r.stdout + r.stderr
            if structured:
                data = json.loads(r.stdout)
                combined = json.dumps(data, ensure_ascii=False) + r.stderr if expected is None else str(data.get("stderr", "")) + r.stderr + str(data.get("diagnostics", ""))
            if expected is None:
                assert r.returncode == 0, (name, combined)
                assert obj.read_bytes()[:4] == b"\x7fELF", obj
            else:
                assert r.returncode != 0 and not obj.exists(), (name, obj)
                assert expected in combined and src.name in combined, (name, combined)
print("native static_assert: 10 traced outcomes")
