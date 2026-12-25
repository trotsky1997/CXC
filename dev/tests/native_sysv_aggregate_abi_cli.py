# SPDX-License-Identifier: Apache-2.0
"""Real CXC/host SysV aggregate argument/return ABI, both directions."""
import argparse
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--elf-host-linker', required=True, type=Path)
    args = parser.parse_args()
    fixtures = Path(__file__).resolve().parent / 'fixtures/07a-sysv-aggregate'
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
               '--target=linux', '-std=c++23']
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        obj = d / 'cxc.o'
        result = subprocess.run(profile + ['-c', str(fixtures/'cxc.cpp'), '-o', str(obj)],
                                text=True, capture_output=True, timeout=60)
        assert result.returncode == 0, result.stderr + result.stdout
        data = obj.read_bytes()
        assert data[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', data, 18)[0] == 62
        exe = d / 'interop'
        subprocess.run([str(args.elf_host_linker.resolve()), '-std=c++23',
                        str(fixtures/'host.cpp'), str(obj), '-o', str(exe)],
                       check=True, timeout=60)
        subprocess.run([str(exe)], check=True, timeout=20)
        # Negative control: deliberately wrong harness contract, not an
        # incompatible call or malformed binary. The same valid ABI must
        # execute safely and distinguish this invocation.
        assert subprocess.run([str(exe), 'negative'], timeout=20).returncode == 2
        source = d / 'wrong-layout.cpp'
        source.write_text('#include "abi.h"\nstatic_assert(sizeof(Mixed)==8);\n', encoding='ascii')
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-I', str(fixtures), str(source)],
                                text=True, capture_output=True, timeout=60)
        assert result.returncode != 0 and 'static assertion' in result.stderr, result.stderr


if __name__ == '__main__':
    main()
