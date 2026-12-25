# SPDX-License-Identifier: Apache-2.0
"""Actual native optimized LowIR and object: tested signed division/remainder."""
import argparse
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory


def function_body(text, name):
    match = re.search(r'(?ms)^function @' + re.escape(name) + r'\([^\n]*\{\n(.*?)^}', text)
    assert match, name
    return match.group(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parent / 'fixtures/14a-tested-div'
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
        quotient = function_body(emitted, 'checked_quotient')
        remainder = function_body(emitted, 'checked_remainder')
        assert re.search(r'\bushr\b[^\n]*\b4\b', quotient), quotient
        assert re.search(r'\band\b[^\n]*\b15\b', remainder), remainder
        # Native execution is tested independently against literal outcomes;
        # don't demand any particular lowering for unrestricted signed operations.
        exe = d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()), '-std=c++23',
                        str(fixtures/'host.cpp'), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        print('native tested division: positive LowIR rewrites and 11 runtime cases passed')


if __name__ == '__main__':
    main()
