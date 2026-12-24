"""Source-only COFF PE x64 COMDAT selection integration test.

Usage:
    python coff_pe_comdat_cli.py STAGE_EXECUTABLE CLANG LLVM_DLLTOOL --directory DIRECTORY
    python coff_pe_link_cli.py --run-image PATH_TO_EXPOSED_EXE

Generated objects and images are retained beneath DIRECTORY. Both device images
must exit with code 73 on Windows x64. Duplicate ordinary external definitions
must fail to link on both devices.
"""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


DEFINITION = 'LIBRARY KERNEL32.dll\nEXPORTS\n    ExitProcess\n'

SHARED_HEADER = """\
#pragma once

inline volatile int cxc_shared_state = 73;

extern "C" __declspec(noinline) int cxc_observe(int);

__declspec(noinline) inline int cxc_shared_code(int delta) {
    volatile int saved = cxc_shared_state;
    return cxc_observe(saved + delta);
}

extern "C" __declspec(noinline) volatile int* cxc_other_address();
extern "C" __declspec(noinline) int cxc_other_value();
"""

ENTRY_CPP = """\
#include "shared.h"

extern "C" __declspec(dllimport) void __stdcall ExitProcess(unsigned int);

extern "C" __declspec(noinline) int cxc_observe(int value) {
    volatile int saved = value;
    return saved;
}

extern "C" __declspec(noinline) int cxc_entry() {
    volatile int* local_address = &cxc_shared_state;
    volatile int* other_address = cxc_other_address();
    const int initial = cxc_shared_code(0);
    *local_address = 70;
    const int other_value = cxc_other_value();
    *other_address = 73;
    const int restored = cxc_shared_code(0);
    const bool valid = local_address == other_address && initial == 73 &&
        other_value == 73 && restored == 73 && *local_address == 73;
    ExitProcess(valid ? 73u : 1u);
    return 1;
}
"""

OTHER_CPP = """\
#include "shared.h"

extern "C" __declspec(noinline) volatile int* cxc_other_address() {
    return &cxc_shared_state;
}

extern "C" __declspec(noinline) int cxc_other_value() {
    return cxc_shared_code(3);
}
"""

# These definitions have ordinary external linkage and are intentionally not
# inline or selectany. Each is compiled into a separate object.
DUPLICATE_FIRST = """\
extern "C" int cxc_duplicate = 11;
extern "C" int cxc_duplicate_other();
extern "C" __declspec(dllimport) void __stdcall ExitProcess(unsigned int);
extern "C" __declspec(noinline) int cxc_entry() {
    ExitProcess(cxc_duplicate + cxc_duplicate_other());
    return 0;
}
"""

DUPLICATE_SECOND = """\
extern "C" int cxc_duplicate = 62;
extern "C" __declspec(noinline) int cxc_duplicate_other() {
    return cxc_duplicate;
}
"""


def check_object_comdats(test, obj):
    """Require real AMD64 COMDAT definitions and associated unwind sections."""
    data = obj.read_bytes()

    def unpack(fmt, offset):
        size = struct.calcsize(fmt)
        test.assertGreaterEqual(offset, 0)
        test.assertLessEqual(offset + size, len(data))
        return struct.unpack_from(fmt, data, offset)

    machine, count, _, symbols_at, symbol_count, optional_size, _ = unpack('<HHIIIHH', 0)
    test.assertEqual(machine, 0x8664)
    test.assertEqual(optional_size, 0)
    strings_at = symbols_at + symbol_count * 18
    strings_size = unpack('<I', strings_at)[0]
    test.assertGreaterEqual(strings_size, 4)
    test.assertLessEqual(strings_at + strings_size, len(data))

    def string_at(index):
        test.assertGreaterEqual(index, 4)
        test.assertLess(index, strings_size)
        start = strings_at + index
        end = data.find(b'\0', start, strings_at + strings_size)
        test.assertGreaterEqual(end, start)
        return data[start:end].decode('ascii')

    def symbol_name(raw):
        if raw[:4] == b'\0\0\0\0':
            return string_at(struct.unpack_from('<I', raw, 4)[0])
        return raw.split(b'\0', 1)[0].decode('ascii')

    sections = {}
    for number in range(1, count + 1):
        header = 20 + (number - 1) * 40
        raw_name = unpack('<8s', header)[0].split(b'\0', 1)[0]
        if raw_name.startswith(b'/'):
            name = string_at(int(raw_name[1:]))
        else:
            name = raw_name.decode('ascii')
        flags = unpack('<I', header + 36)[0]
        sections[number] = (name, flags)

    definitions = {}
    selections = {}
    index = 0
    while index < symbol_count:
        offset = symbols_at + index * 18
        raw, value, section, _, storage, aux_count = unpack('<8sIhHBB', offset)
        test.assertLess(index + aux_count, symbol_count)
        name = symbol_name(raw)
        if storage == 2 and section > 0:
            definitions[name] = section
        if storage == 3 and section > 0 and aux_count and value == 0:
            if name == sections[section][0]:
                aux = offset + 18
                low = unpack('<H', aux + 12)[0]
                selection = unpack('<B', aux + 14)[0]
                high = unpack('<H', aux + 16)[0]
                selections[section] = (selection, low | (high << 16))
        index += 1 + aux_count

    code = [section for name, section in definitions.items() if 'cxc_shared_code' in name]
    state = [section for name, section in definitions.items() if 'cxc_shared_state' in name]
    test.assertEqual(len(code), 1, str(obj))
    test.assertEqual(len(state), 1, str(obj))
    for section in (code[0], state[0]):
        test.assertTrue(sections[section][1] & 0x1000, 'missing COMDAT flag')
        test.assertIn(selections[section][0], (2, 3, 4, 6, 7))
    test.assertTrue(sections[code[0]][1] & 0x20000000)
    for prefix in ('.pdata', '.xdata'):
        associated = [number for number, (name, flags) in sections.items()
                      if name.startswith(prefix) and flags & 0x1000 and
                      selections.get(number) == (5, code[0])]
        test.assertTrue(associated, f'{obj}: missing associated {prefix}')


class CoffPeComdatCLI(unittest.TestCase):
    stage = None
    clang = None
    dlltool = None
    directory = None

    def run_tool(self, args):
        return subprocess.run(args, capture_output=True, text=True, timeout=30, check=False)

    def compile_source(self, case, stem, source):
        source_path = case / (stem + '.cpp')
        obj = case / (stem + '.obj')
        source_path.write_bytes(source.encode('ascii'))
        process = self.run_tool([
            self.clang, '--target=x86_64-pc-windows-msvc', '-std=c++17', '-O0',
            '-fno-exceptions', '-funwind-tables', '-c', str(source_path), '-o', str(obj),
        ])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(obj.is_file(), str(obj))
        return obj

    def create_case(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-comdat-', dir=self.directory))
        definition = case / 'kernel32.def'
        library = case / 'KERNEL32.lib'
        definition.write_bytes(DEFINITION.encode('ascii'))
        process = self.run_tool([
            self.dlltool, '-m', 'i386:x86-64', '-d', str(definition), '-l', str(library),
        ])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(library.is_file(), str(library))
        return case, library

    def manifest(self, case, objects):
        manifest = case / 'objects.txt'
        manifest.write_bytes((''.join(obj.name + '\n' for obj in objects)).encode('ascii'))
        return manifest

    def link(self, manifest, device, output, library):
        process = self.run_tool([
            self.stage, 'coff-link-exe', str(manifest), '--device', device,
            '--symbol', 'cxc_entry', '--output', str(output),
            '--import-library', str(library),
        ])
        self.assertTrue(process.stdout, process.stderr)
        document = json.loads(process.stdout)
        self.assertEqual(document['schema'], 'cxc.gpu-stage.v1')
        self.assertEqual(document['stage'], 'coff-link-exe')
        self.assertEqual(document['requested'], device)
        return process, document

    def test_shared_inline_code_and_state(self):
        case, library = self.create_case()
        (case / 'shared.h').write_bytes(SHARED_HEADER.encode('ascii'))
        entry = self.compile_source(case, 'entry', ENTRY_CPP)
        other = self.compile_source(case, 'other', OTHER_CPP)
        for obj in (entry, other):
            check_object_comdats(self, obj)
        for order, objects in (('forward', (entry, other)), ('reverse', (other, entry))):
            manifest = self.manifest(case, objects)
            for device in ('cpu', 'gpu'):
                with self.subTest(order=order, device=device):
                    output = case / (device + '-' + order + '.exe')
                    process, document = self.link(manifest, device, output, library)
                    self.assertEqual(process.returncode, 0, document)
                    self.assertTrue(document['ok'], document)
                    self.assertEqual(document['device'], device)
                    self.assertTrue(output.is_file(), str(output))
                    print(f'Windows COMDAT fixture ready for {device}: {output}')

    def test_duplicate_non_comdat_external_is_rejected(self):
        case, library = self.create_case()
        first = self.compile_source(case, 'first', DUPLICATE_FIRST)
        second = self.compile_source(case, 'second', DUPLICATE_SECOND)
        manifest = self.manifest(case, (first, second))
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '-duplicate.exe')
                self.assertFalse(output.exists())
                process, document = self.link(manifest, device, output, library)
                self.assertNotEqual(process.returncode, 0, document)
                self.assertFalse(document['ok'], document)
                diagnostic = json.dumps(document) + '\n' + process.stderr
                self.assertIn('cxc_duplicate', diagnostic)
                self.assertTrue(any(word in diagnostic.lower() for word in
                                    ('duplicate', 'multiple', 'already defined', 'ambiguous')), diagnostic)
                self.assertFalse(output.exists())


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage')
    parser.add_argument('clang')
    parser.add_argument('llvm_dlltool')
    parser.add_argument('--directory', required=True, type=Path)
    args = parser.parse_args()
    CoffPeComdatCLI.stage = args.stage
    CoffPeComdatCLI.clang = args.clang
    CoffPeComdatCLI.dlltool = args.llvm_dlltool
    CoffPeComdatCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
