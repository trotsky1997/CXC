# SPDX-License-Identifier: Apache-2.0
"""Exercise native CXC GPU lexical analysis on local source and header frames."""

import argparse
import json
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    args = parser.parse_args()

    root = args.directory.resolve()
    root.mkdir(parents=True, exist_ok=True)
    source = root / "native source 42.cpp"
    header = root / "local header 17.hpp"

    # Write bytes to preserve the intended mixture of physical line endings.
    header.write_bytes(
        '#pragma once\r\n'
        '// Local header: café, 17.\n'
        'inline int header_value(int input) {\r\n'
        '    const int header_weight = input + 17;\n'
        '    return header_weight;\r\n'
        '}\n'.encode('utf-8')
    )
    source.write_bytes(
        '#include "local header 17.hpp"\r\n'
        '// UTF-8 comment: naïve résumé.\n'
        '/* A block comment\r\n'
        '   continued on another line. */\n'
        'const char* label = "café 42";\r\n'
        'int source_value(int input) {\n'
        '    const int source_weight = header_value(input) + 42;\r\n'
        '    return source_weight;\n'
        '}\r\n'.encode('utf-8')
    )

    result = subprocess.run(
        [str(args.cxc.resolve()), "emit", "editor-facts", "--backend=native", "-std=c++23",
         "--compile-device=gpu",  str(source)],
        cwd=root, capture_output=True, text=True, encoding="utf-8", timeout=90,
    )
    assert result.returncode == 0, result.stdout + result.stderr
    facts = json.loads(result.stdout)
    lexical = facts["lexicalAnalysis"]
    assert lexical["requested"] == lexical["device"] == "gpu", lexical
    assert lexical["status"] == "computed", lexical
    assert lexical["gpuFiles"] >= 2, lexical
    assert lexical["cpuFiles"] == 0, lexical

    scope = facts["scopeLookups"]
    for name in ("source_weight", "header_weight"):
        assert any(row["name"] == name and row["matchCount"] > 0
                   for row in scope["rows"]), (name, scope)


if __name__ == "__main__":
    main()
