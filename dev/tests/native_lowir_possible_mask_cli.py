# SPDX-License-Identifier: Apache-2.0
"""Actual native possible-bits mask simplifications and safe runtime controls."""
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
    fixtures = Path(__file__).resolve().parent/'fixtures/14a-possible-mask'
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++23', '-O2']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        lowir, obj = d/'probe.lowir', d/'probe.o'
        for output, option in ((lowir,[profile[0], "emit", "lowir", *profile[1:]]),(obj,[*profile, "-c"])):
            result = subprocess.run([*option, str(fixtures/'probe.cpp'), '-o', str(output)],
                                    text=True,capture_output=True,timeout=60)
            assert result.returncode == 0,result.stderr+result.stdout
        emitted = lowir.read_text()
        for name in ['keep_shift','keep_zext','keep_shift64']:
            body = function_body(emitted,name)
            assert not re.search(r'\band\b',body),body
        for name in ['clear_shift','clear_zext','clear_shift64']:
            body = function_body(emitted,name)
            assert re.search(r'\breturn\b[^\n]*\b0\b',body),body
            assert not re.search(r'\b(?:and|shl)\b',body),body
        # The partial-mask and sign-extension controls may lower in other
        # equivalent ways, so use their literal value assertions instead.
        exe = d/'probe'
        subprocess.run([str(args.elf_host_linker.resolve()),'-std=c++23',
                        str(fixtures/'host.cpp'),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        print('native possible-bits mask: six simplified LowIR functions and 43 runtime checks passed')


if __name__ == '__main__':
    main()
