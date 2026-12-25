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
    args = [str(options.compiler.resolve()), "emit", "editor-facts", '--backend=native', '--compile-device=cpu',
            '-std=c++29',  str(source)]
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

    # Declaration-only standard-shaped fixture for the semantic producer.
    # This is not a test of the complete SDK std::optional implementation;
    # no deliberately invalid access is ever executed.
    optional = directory / 'optional-facts.cpp'
    text = (
        'namespace std { struct nullopt_t {}; template<class T> struct optional {'
        ' optional(); optional(nullopt_t); optional(T); T value() const; }; }\n'
        'namespace foreign { template<class T> struct optional { optional(); T value() const; }; }\n'
        'int empty() { return std::optional<int>{}.value(); }\n'
        'int null_value() { return std::optional<int>(std::nullopt_t{}).value(); }\n'
        'int engaged() { return std::optional<int>{1}.value(); }\n'
        'int other() { return foreign::optional<int>{}.value(); }\n'
    )
    optional.write_text(text, encoding='utf8')
    result = subprocess.run(args[:-1]+[str(optional)], text=True, capture_output=True)
    assert result.returncode == 0, result.stderr
    facts=json.loads(result.stdout)
    observations=[row['optionalValueAccess'] for row in facts['observations']
                  if 'optionalValueAccess' in row]
    proven=[row for row in observations if row['state']=='disengaged-temporary']
    expected={text.index('.value()',text.index('int empty'))+1,
              text.index('.value()',text.index('int null_value'))+1}
    ranges=set()
    for row in proven:
        member=row['member']
        assert member['extent']=='byte-range', row
        r=member['range']
        assert text[r['beginByte']:r['endByte']]=='value', row
        ranges.add(r['beginByte'])
    assert ranges==expected, (ranges,expected,observations)
    (directory/'optional-facts.json').write_text(json.dumps(facts),encoding='utf8')

if __name__ == '__main__':
    main()
