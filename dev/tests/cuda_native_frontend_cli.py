# SPDX-License-Identifier: Apache-2.0
"""Exercise real device-backed semantic queries through the native CXC frontend."""

import argparse
import json
from pathlib import Path
import subprocess
import shutil


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--linker")
    args = parser.parse_args()
    root = args.directory.resolve()
    root.mkdir(parents=True, exist_ok=True)
    source = root / "native_cuda_queries.cpp"
    source.write_text(
        "long promote(int value) {\n"
        "    long score = value;\n"
        "    return score;\n"
        "}\n"
        'extern "C" int read_weight(int value) {\n'
        "    const int weight = value + 2;\n"
        "    return weight;\n"
        "}\n",
        encoding="utf-8",
    )
    result = subprocess.run(
        [args.cxc.resolve(), "emit", "editor-facts", "--backend=native", "-std=c++29", "--compile-device=gpu",
          source],
        cwd=root, capture_output=True, text=True, timeout=90,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    facts = json.loads(result.stdout)
    scope = facts["scopeLookups"]
    assert scope["requested"] == scope["device"] == "gpu", scope
    assert any(row["name"] == "weight" and row["matchCount"] > 0 for row in scope["rows"]), scope
    shapes = facts["typeShapeQueries"]
    assert shapes["requested"] == shapes["device"] == "gpu" and shapes["status"] == "computed", shapes
    assert shapes["rows"], shapes

    obj = root / "native_cuda_queries.o"
    result = subprocess.run(
        [args.cxc.resolve(), "--backend=native", "-std=c++29", "--compile-device=gpu",
         "-O2", "-c", source, "-o", obj],
        cwd=root, capture_output=True, text=True, timeout=90,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    consumer = root / "consumer.cpp"
    consumer.write_text(
        'extern "C" int read_weight(int);\n'
        'int main() { return read_weight(40) == 42 && read_weight(-3) == -1 ? 0 : 1; }\n',
        encoding="utf-8",
    )
    host = args.linker or shutil.which("c++")
    if not host:
        parser.error("the native link test needs a host C++ compiler")
    executable = root / "consumer"
    result = subprocess.run([host, consumer, obj, "-o", executable], cwd=root,
                            capture_output=True, text=True, timeout=60)
    assert result.returncode == 0, result.stdout + result.stderr
    result = subprocess.run([executable], cwd=root, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stdout + result.stderr


if __name__ == "__main__":
    main()
