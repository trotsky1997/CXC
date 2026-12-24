# SPDX-License-Identifier: Apache-2.0
"""Compile ordinary C++ with the native CXC driver to two ELF targets."""
import argparse
from pathlib import Path
import struct
import subprocess

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--elf-host-linker", type=Path)
    options = parser.parse_args()
    directory = options.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / "native.cpp"
    source.write_text('extern "C" int twice_plus(int value) { return value * 2 + 9; }\n', encoding="utf8")
    for target, machine in (("linux",62),("aarch64-linux-gnu",183)):
        artifact = directory / (target + ".o")
        process = subprocess.run([str(options.compiler.resolve()), "--backend=native","--compile-device=cpu",
                                  "--target="+target,"-std=c++29","-c",str(source),"-o",str(artifact)],
                                 cwd=directory, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        assert process.returncode == 0, process.stderr
        data = artifact.read_bytes()
        assert data[:4] == b"\x7fELF" and data[4:6] == b"\x02\x01"
        assert struct.unpack_from("<HH",data,16) == (1,machine)
        assert b"twice_plus\x00" in data
    if options.elf_host_linker:
        consumer = Path(__file__).with_name("native_elf_host_consumer.cpp").resolve()
        executable = directory / "elf-native-consumer"
        subprocess.run([str(options.elf_host_linker.resolve()), "-std=c++23", str(consumer),
                        str(directory / "linux.o"), "-o", str(executable)], check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)

if __name__ == "__main__":
    main()
