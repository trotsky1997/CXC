# SPDX-License-Identifier: Apache-2.0
"""Exercise Cpp2 translation and native CXC interpretation with real tools."""
import argparse
import json
from pathlib import Path
import subprocess


def run(args, directory):
    result = subprocess.run(
        [str(arg) for arg in args],
        cwd=directory,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        timeout=60,
    )
    assert result.returncode == 0, result.stderr + result.stdout
    return result.stdout


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cppfront', required=True, type=Path)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--include', required=True, type=Path)
    parser.add_argument('--runtime-include', required=True, type=Path)
    parser.add_argument('--directory', required=True, type=Path)
    options = parser.parse_args()

    directory = options.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / 'scalar.cpp2'
    generated = directory / 'scalar.cpp'
    source.write_text(
        'square: (value: int) -> int = value * value;\n'
        'main: () -> int = square(7);\n',
        encoding='utf8',
    )

    run([
        options.cppfront.resolve(),
        source,
        '-output', generated,
        '-cx-map',
    ], directory)
    assert generated.is_file(), f'cppfront did not create {generated}'
    assert Path(str(generated) + '.cxmap').is_file(), 'cppfront did not create the CX source map'

    compiler = options.compiler.resolve()
    include = options.include.resolve()
    runtime = options.runtime_include.resolve()
    profile = ['-I', runtime, '-include', 'cx/cpp2_native_core.hpp']
    facts = json.loads(run([
        compiler, "emit", "editor-facts",
        '--backend=native',
        '-std=c++29',
        *profile,
        
        '-I', include,
        generated,
    ], directory))
    assert facts['format'] == 'cxc.editor-facts.v1', facts
    assert facts['types'] and facts['observations'], facts
    assert any(row.get('name') == 'square' for row in facts['entities']), facts

    result = json.loads(run([
        compiler, "interpret",
        '--backend=native',
        '-std=c++29',
        *profile,
        
        '--json',
        '-I', include,
        generated,
    ], directory))
    assert result['ok'] and result['value'] == 49, result


if __name__ == '__main__':
    main()
