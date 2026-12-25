# SPDX-License-Identifier: Apache-2.0
"""Native optimized LowIR and object preserve observable effects."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def function_body(text, name):
    # LowIR function definitions start on their own line, whereas
    # declarations have no body. Don't confuse external declarations
    # or symbols mentioned by another function with this body.
    match = re.search(r'(?ms)^function @' + re.escape(name) + r'\([^\n]*\{\n(.*?)^}', text)
    assert match, name
    return match.group(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parent / 'fixtures/03b-lowir-effects'
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++23', '-O2']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        lowir = d / 'probe.lowir'
        obj = d / 'probe.o'
        for output, option in ((lowir, [profile[0], "emit", "lowir", *profile[1:]]), (obj, [*profile, "-c"])):
            result = subprocess.run([*option, str(fixtures/'probe.cpp'), '-o', str(output)],
                                    text=True, capture_output=True, timeout=60)
            assert result.returncode == 0, result.stderr + result.stdout
        emitted = lowir.read_text()
        probe = function_body(emitted, 'optimizer_probe')
        runtime = function_body(emitted, 'optimizer_conditional')
        assert any('load' in line and 'volatile' in line for line in probe.splitlines()), probe
        assert '1234567' not in probe, probe
        assert any('call' in line and '@selected_marker' in line for line in probe.splitlines()), probe
        assert not any('call' in line and '@other_marker' in line for line in probe.splitlines()), probe
        # Runtime-dependent comparison cannot discard either side: the
        # host effect counter confirms which path ran per input.
        for callee in ('@selected_marker', '@other_marker'):
            assert any('call' in line and callee in line for line in runtime.splitlines()), runtime
        exe = d / 'probe'
        subprocess.run([str(args.elf_host_linker.resolve()), '-std=c++23',
                        str(fixtures/'host.cpp'), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)


if __name__ == '__main__':
    main()
