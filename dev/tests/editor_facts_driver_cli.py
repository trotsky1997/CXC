# SPDX-License-Identifier: Apache-2.0
"""Exercise editor facts from the real native CXC driver."""
import argparse
import json
import subprocess
from pathlib import Path

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--directory', required=True, type=Path)
    options = parser.parse_args()
    directory = options.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / 'facts.cpp'
    source.write_text('int double_value(int x) { return 2*x; }\n'
                      'int main() { int values[3] = {1,2,3}; return double_value(values[1]); }\n', encoding='utf8')
    args = [str(options.compiler.resolve()), '--backend=native', '--compile-device=cpu',
            '-std=c++29', '--emit-editor-facts', str(source)]
    run = subprocess.run(args, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert run.returncode == 0, run.stderr
    report = json.loads(run.stdout)
    assert report['format'] == 'cxc.editor-facts.v1'
    assert report['types'] and report['observations']
    assert any(row.get('name') == 'double_value' for row in report['entities'])
    destination = directory / 'explicit-facts.json'
    explicit = subprocess.run(args + ['-o', str(destination)], text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert explicit.returncode == 0 and not explicit.stdout, explicit.stderr
    assert json.loads(destination.read_text(encoding='utf8'))['format'] == 'cxc.editor-facts.v1'
    (directory / 'facts.json').write_text(json.dumps(report), encoding='utf8')

if __name__ == '__main__':
    main()
