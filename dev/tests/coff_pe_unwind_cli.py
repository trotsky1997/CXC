"""Source-only COFF PE x64 unwind integration test.

Usage:
    python coff_pe_unwind_cli.py STAGE_EXECUTABLE CLANG LLVM_DLLTOOL --directory DIRECTORY
    python coff_pe_link_cli.py --run-image PATH_TO_EXPOSED_EXE

Generated images are retained beneath DIRECTORY for the native Windows runner.
Both device images must exit with code 73 on Windows x64.
"""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


KERNEL32_DEFINITION = 'LIBRARY KERNEL32.dll\nEXPORTS\n    ExitProcess\n'
NTDLL_DEFINITION = 'LIBRARY ntdll.dll\nEXPORTS\n    RtlLookupFunctionEntry\n'

ENTRY_CPP = """\
struct RuntimeFunction {
    unsigned long BeginAddress;
    unsigned long EndAddress;
    unsigned long UnwindData;
};

extern "C" __declspec(dllimport) void __stdcall ExitProcess(unsigned int);
extern "C" __declspec(dllimport) RuntimeFunction* __stdcall
RtlLookupFunctionEntry(unsigned long long, unsigned long long*, void*);
extern "C" __declspec(noinline) int cxc_callee(int);
extern "C" __declspec(noinline) int cxc_entry();

extern "C" __declspec(noinline) int cxc_entry() {
    unsigned long long entry_base = 0;
    unsigned long long callee_base = 0;
    const unsigned long long entry_pc =
        reinterpret_cast<unsigned long long>(&cxc_entry);
    const unsigned long long callee_pc =
        reinterpret_cast<unsigned long long>(&cxc_callee);
    RuntimeFunction* entry = RtlLookupFunctionEntry(entry_pc, &entry_base, nullptr);
    RuntimeFunction* callee = RtlLookupFunctionEntry(callee_pc, &callee_base, nullptr);
    const int value = cxc_callee(70);
    const bool valid = entry && callee && entry_base && entry_base == callee_base &&
        entry_base + entry->BeginAddress == entry_pc &&
        callee_base + callee->BeginAddress == callee_pc &&
        entry->EndAddress > entry->BeginAddress &&
        callee->EndAddress > callee->BeginAddress &&
        entry->UnwindData && callee->UnwindData;
    ExitProcess(valid && value == 73 ? 73u : 1u);
    return 1;
}
"""

CALLEE_CPP = """\
extern "C" __declspec(noinline) int cxc_leaf(int value) {
    volatile int saved = value;
    return saved + 3;
}

extern "C" __declspec(noinline) int cxc_callee(int value) {
    volatile int saved = value;
    return cxc_leaf(saved);
}
"""


def check_pe_unwind(test, image):
    """Check the file-backed AMD64 exception directory and unwind records."""
    data = image.read_bytes()

    def unpack(fmt, offset):
        size = struct.calcsize(fmt)
        test.assertGreaterEqual(offset, 0)
        test.assertLessEqual(offset + size, len(data))
        return struct.unpack_from(fmt, data, offset)

    test.assertEqual(data[:2], b'MZ')
    pe = unpack('<I', 0x3c)[0]
    test.assertEqual(unpack('<4s', pe)[0], b'PE\0\0')
    machine, section_count = unpack('<HH', pe + 4)
    test.assertEqual(machine, 0x8664)
    optional_size = unpack('<H', pe + 20)[0]
    optional = pe + 24
    test.assertGreaterEqual(optional_size, 112 + 4 * 8)
    test.assertLessEqual(optional + optional_size, len(data))
    test.assertEqual(unpack('<H', optional)[0], 0x20b)
    directory_count = unpack('<I', optional + 108)[0]
    test.assertGreaterEqual(directory_count, 4)
    test.assertLessEqual(112 + directory_count * 8, optional_size)
    exception_rva, exception_size = unpack('<II', optional + 112 + 3 * 8)
    test.assertGreater(exception_rva, 0)
    test.assertEqual(exception_rva % 4, 0)
    test.assertGreaterEqual(exception_size, 24)
    test.assertEqual(exception_size % 12, 0)

    sections = []
    table = optional + optional_size
    for index in range(section_count):
        header = table + index * 40
        test.assertLessEqual(header + 40, len(data))
        virtual_size, rva, raw_size, raw = unpack('<IIII', header + 8)
        flags = unpack('<I', header + 36)[0]
        test.assertLessEqual(raw + raw_size, len(data))
        sections.append((rva, virtual_size, raw_size, raw, flags))

    def locate(rva, size, executable=False):
        test.assertGreater(rva, 0)
        test.assertGreater(size, 0)
        matches = []
        for start, virtual_size, raw_size, raw, flags in sections:
            if (start <= rva and rva + size <= start + raw_size and
                    rva + size <= start + (virtual_size or raw_size) and
                    (not executable or flags & 0x20000000)):
                matches.append(raw + rva - start)
        test.assertEqual(len(matches), 1, f'unmapped or ambiguous RVA {rva:#x}')
        return matches[0]

    table_offset = locate(exception_rva, exception_size)
    previous_end = 0
    for offset in range(table_offset, table_offset + exception_size, 12):
        begin, end, unwind = unpack('<III', offset)
        test.assertGreaterEqual(begin, previous_end, 'unsorted or overlapping functions')
        test.assertGreater(end, begin, 'empty runtime function range')
        locate(begin, end - begin, executable=True)
        test.assertGreater(unwind, 0)
        test.assertEqual(unwind % 4, 0)
        header = locate(unwind, 4)
        version_flags, _, code_count, _ = unpack('<BBBB', header)
        version = version_flags & 7
        flags = version_flags >> 3
        test.assertIn(version, (1, 2))
        test.assertEqual(flags & ~7, 0)
        test.assertFalse(flags & 4 and flags & 3, 'invalid chained unwind flags')
        # Unwind codes are two-byte slots, padded to an even slot count.
        size = 4 + ((code_count + 1) & ~1) * 2
        if flags & 4:
            size += 12
        elif flags & 3:
            size += 4
        locate(unwind, size)
        previous_end = end


class CoffPeUnwindCLI(unittest.TestCase):
    stage = None
    clang = None
    dlltool = None
    directory = None

    def run_tool(self, args):
        return subprocess.run(args, capture_output=True, text=True, timeout=30, check=False)

    def compile_case(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-unwind-', dir=self.directory))
        for stem, source in (('entry', ENTRY_CPP), ('callee', CALLEE_CPP)):
            source_path = case / (stem + '.cpp')
            obj = case / (stem + '.obj')
            source_path.write_bytes(source.encode('ascii'))
            process = self.run_tool([
                self.clang, '--target=x86_64-pc-windows-msvc', '-O0',
                '-fno-exceptions', '-funwind-tables', '-c', str(source_path), '-o', str(obj),
            ])
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertTrue(obj.is_file(), str(obj))
        libraries = []
        for name, definition in (('KERNEL32', KERNEL32_DEFINITION), ('ntdll', NTDLL_DEFINITION)):
            definition_path = case / (name + '.def')
            library = case / (name + '.lib')
            definition_path.write_bytes(definition.encode('ascii'))
            process = self.run_tool([
                self.dlltool, '-m', 'i386:x86-64', '-d', str(definition_path), '-l', str(library),
            ])
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertTrue(library.is_file(), str(library))
            libraries.append(library)
        manifest = case / 'objects.txt'
        manifest.write_bytes(b'entry.obj\ncallee.obj\n')
        return case, manifest, libraries

    def link(self, manifest, device, output, libraries):
        args = [self.stage, 'coff-link-exe', str(manifest), '--device', device,
                '--symbol', 'cxc_entry', '--output', str(output)]
        for library in libraries:
            args.extend(['--import-library', str(library)])
        process = self.run_tool(args)
        self.assertTrue(process.stdout, process.stderr)
        document = json.loads(process.stdout)
        self.assertEqual(document['schema'], 'cxc.gpu-stage.v1')
        self.assertEqual(document['stage'], 'coff-link-exe')
        self.assertEqual(document['requested'], device)
        return process.returncode, document

    def test_native_unwind_tables(self):
        case, manifest, libraries = self.compile_case()
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '.exe')
                code, document = self.link(manifest, device, output, libraries)
                self.assertEqual(code, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                self.assertTrue(output.is_file(), str(output))
                check_pe_unwind(self, output)
                print(f'Windows unwind fixture ready for {device}: {output}')


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage')
    parser.add_argument('clang')
    parser.add_argument('llvm_dlltool')
    parser.add_argument('--directory', required=True, type=Path)
    args = parser.parse_args()
    CoffPeUnwindCLI.stage = args.stage
    CoffPeUnwindCLI.clang = args.clang
    CoffPeUnwindCLI.dlltool = args.llvm_dlltool
    CoffPeUnwindCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
