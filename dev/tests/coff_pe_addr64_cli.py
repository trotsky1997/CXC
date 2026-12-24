"""Source-only AMD64 COFF ADDR64 to PE integration test.

Usage:
    python coff_pe_addr64_cli.py STAGE_EXECUTABLE CLANG --directory DIRECTORY

Retains cpu.exe and gpu.exe in a fresh directory beneath DIRECTORY.
On Windows, run either image with coff_pe_link_cli.py --run-image PATH.
"""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


ENTRY_ASSEMBLY = """\
.text
.globl cxc_entry
.def cxc_entry; .scl 2; .type 32; .endef
cxc_entry:
    movq cxc_value_pointer(%rip), %rax
    movl (%rax), %eax
    retq
"""

POINTER_ASSEMBLY = """\
.data
.p2align 3
.globl cxc_value_pointer
cxc_value_pointer:
    .quad cxc_initialized_value
"""

VALUE_ASSEMBLY = """\
.data
.p2align 2
.globl cxc_initialized_value
cxc_initialized_value:
    .long 73
"""


def check_pe_relocations(path):
    data = path.read_bytes()

    def read(fmt, offset):
        size = struct.calcsize(fmt)
        if offset < 0 or offset > len(data) - size:
            raise AssertionError(f'{path}: out-of-bounds PE read at {offset:#x}')
        return struct.unpack_from(fmt, data, offset)

    if read('<2s', 0)[0] != b'MZ':
        raise AssertionError(f'{path}: missing DOS signature')
    pe = read('<I', 0x3c)[0]
    if read('<4s', pe)[0] != b'PE\0\0':
        raise AssertionError(f'{path}: missing PE signature')
    machine, sections = read('<HH', pe + 4)
    if machine != 0x8664:
        raise AssertionError(f'{path}: expected AMD64, got {machine:#x}')
    optional_size = read('<H', pe + 20)[0]
    optional = pe + 24
    if optional_size < 112 + 6 * 8 or optional + optional_size > len(data):
        raise AssertionError(f'{path}: truncated optional header')
    if read('<H', optional)[0] != 0x20b:
        raise AssertionError(f'{path}: expected PE32+')
    dll_flags = read('<H', optional + 70)[0]
    if not dll_flags & 0x40:
        raise AssertionError(f'{path}: DYNAMIC_BASE is absent')
    directory_count = read('<I', optional + 108)[0]
    if directory_count < 6:
        raise AssertionError(f'{path}: base relocation directory is absent')
    reloc_rva, reloc_size = read('<II', optional + 112 + 5 * 8)
    if not reloc_rva or reloc_size < 8:
        raise AssertionError(f'{path}: empty base relocation directory')

    section_table = optional + optional_size
    reloc_offset = None
    for index in range(sections):
        header = section_table + index * 40
        virtual_size, virtual_address, raw_size, raw_offset = read('<IIII', header + 8)
        delta = reloc_rva - virtual_address
        if 0 <= delta < max(virtual_size, raw_size) and delta <= raw_size:
            if reloc_size > raw_size - delta:
                raise AssertionError(f'{path}: relocation directory exceeds section data')
            reloc_offset = raw_offset + delta
            break
    if reloc_offset is None or reloc_offset > len(data) - reloc_size:
        raise AssertionError(f'{path}: relocation directory is outside file data')

    cursor = reloc_offset
    end = cursor + reloc_size
    dir64_count = 0
    while cursor < end:
        if end - cursor < 8:
            raise AssertionError(f'{path}: truncated relocation block header')
        page_rva, block_size = read('<II', cursor)
        if block_size < 8 or block_size % 2 or block_size > end - cursor:
            raise AssertionError(f'{path}: invalid relocation block size {block_size}')
        for entry_offset in range(cursor + 8, cursor + block_size, 2):
            entry = read('<H', entry_offset)[0]
            if entry >> 12 == 10:  # IMAGE_REL_BASED_DIR64
                if page_rva + (entry & 0xfff) + 8 > 0x100000000:
                    raise AssertionError(f'{path}: invalid DIR64 target RVA')
                dir64_count += 1
        cursor += block_size
    if not dir64_count:
        raise AssertionError(f'{path}: no DIR64 base relocation')


class CoffPeAddr64CLI(unittest.TestCase):
    stage = None
    clang = None
    directory = None

    def test_addr64(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-addr64-', dir=self.directory))
        print(f'Output directory: {case}', flush=True)
        objects = []
        for stem, source in (('entry', ENTRY_ASSEMBLY),
                             ('pointer', POINTER_ASSEMBLY),
                             ('value', VALUE_ASSEMBLY)):
            assembly = case / (stem + '.s')
            obj = case / (stem + '.obj')
            assembly.write_bytes(source.encode('ascii'))
            process = subprocess.run(
                [self.clang, '--target=x86_64-pc-windows-msvc', '-c',
                 '-x', 'assembler', str(assembly), '-o', str(obj)],
                capture_output=True, text=True, timeout=30, check=False,
            )
            self.assertEqual(process.returncode, 0,
                             f'{stem}: stdout={process.stdout}\nstderr={process.stderr}')
            self.assertTrue(obj.is_file(), str(obj))
            objects.append(obj.name)

        manifest = case / 'objects.txt'
        manifest.write_bytes(('\n'.join(objects) + '\n').encode('ascii'))
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '.exe')
                process = subprocess.run(
                    [self.stage, 'coff-link-exe', str(manifest), '--device', device,
                     '--symbol', 'cxc_entry', '--output', str(output)],
                    capture_output=True, text=True, timeout=30, check=False,
                )
                self.assertEqual(process.returncode, 0,
                                 f'{device}: stdout={process.stdout}\nstderr={process.stderr}')
                document = json.loads(process.stdout)
                self.assertEqual(document['schema'], 'cxc.gpu-stage.v1', document)
                self.assertEqual(document['stage'], 'coff-link-exe', document)
                self.assertEqual(document['requested'], device, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device, document)
                relocations = document['relocations']
                count = len(relocations) if isinstance(relocations, list) else relocations
                self.assertGreater(count, 0, document)
                self.assertTrue(output.is_file(), str(output))
                check_pe_relocations(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage')
    parser.add_argument('clang')
    parser.add_argument('--directory', type=Path, required=True)
    args = parser.parse_args()
    CoffPeAddr64CLI.stage = args.stage
    CoffPeAddr64CLI.clang = args.clang
    CoffPeAddr64CLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
