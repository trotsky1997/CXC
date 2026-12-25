#!/usr/bin/env python3
"""Trace the canonical view producer and observe that old requests never touch their output."""
import argparse, json, subprocess, tempfile
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("--compiler", type=Path, required=True)
exe = str(p.parse_args().compiler.resolve())
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    (root/"source.cpp").write_text("int answer() { return 42; }\n")
    for kind in ("ast", "types", "semantics", "editor-facts", "lowir"):
        output = root / (kind + ".out")
        output.write_bytes(b"old content\n")
        for location in ([], ["--backend=native"]):
            run = subprocess.run([exe, *location, "--emit-" + kind, "source.cpp", "-o", str(output), "--json"], cwd=root, capture_output=True)
            envelope = json.loads(run.stdout)
            assert run.returncode and not envelope["ok"] and output.read_bytes() == b"old content\n"
        run = subprocess.run([exe, "emit", kind, "--backend=native", "source.cpp", "-o", str(output)], cwd=root, capture_output=True)
        assert not run.returncode and output.read_bytes() not in (b"", b"old content\n"), (kind, run.stderr)
print("modern native view routes: 5 written artifacts, 10 preserved destination sentinels")
