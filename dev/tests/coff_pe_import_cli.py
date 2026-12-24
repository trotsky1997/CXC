"""Source-only COFF PE import integration test.

Usage:
    python coff_pe_import_cli.py STAGE_EXECUTABLE CLANG LLVM_DLLTOOL --directory DIRECTORY
    python coff_pe_import_cli.py STAGE_EXECUTABLE CLANG LLVM_DLLTOOL --directory DIRECTORY --lld-link LLD_LINK

Generated images are retained beneath DIRECTORY for the native Windows runner:
    python coff_pe_link_cli.py --run-image PATH_TO_EXPOSED_EXE
"""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


DEFINITION = 'LIBRARY KERNEL32.dll\nEXPORTS\n    ExitProcess\n'
ENTRY_ASSEMBLY = """\
.text
.globl cxc_entry
.def cxc_entry; .scl 2; .type 32; .endef
cxc_entry:
    subq $40, %rsp
    movl $73, %ecx
    callq *__imp_ExitProcess(%rip)
    addq $40, %rsp
    retq
"""

ORDINAL_LIBRARY_DEFINITION = 'LIBRARY cxordinal.dll\nEXPORTS\n    cx_answer @27 NONAME\n'
ORDINAL_DLL_ASSEMBLY = """\
.text
.globl cx_answer
.def cx_answer; .scl 2; .type 32; .endef
cx_answer:
    movl $73, %eax
    retq
"""
ORDINAL_ENTRY_ASSEMBLY = ENTRY_ASSEMBLY.replace(
    '    movl $73, %ecx', '    callq *__imp_cx_answer(%rip)\n    movl %eax, %ecx')
ORDINAL_ENTRY_CPP = """\
extern "C" int cx_answer();
extern "C" int (*__imp_cx_answer)();
extern "C" void ExitProcess(unsigned int);

extern "C" int cxc_entry() {
    const int direct = cx_answer();
    const int indirect = __imp_cx_answer();
    ExitProcess(direct == indirect ? static_cast<unsigned int>(direct) : 1);
    return 0;
}
"""


def check_pe_imports(test, image, expected=None):
    """Inspect PE32+ imports using bounded reads and file-backed RVA mappings."""
    if expected is None:
        expected = {b'kernel32.dll': b'ExitProcess'}
    data = image.read_bytes()

    def unpack(fmt, offset):
        size = struct.calcsize(fmt)
        test.assertGreaterEqual(offset, 0)
        test.assertLessEqual(offset + size, len(data))
        return struct.unpack_from(fmt, data, offset)

    test.assertEqual(data[:2], b'MZ')
    pe = unpack('<I', 0x3c)[0]
    test.assertEqual(unpack('<4s', pe)[0], b'PE\0\0')
    machine, sections = unpack('<HH', pe + 4)
    test.assertEqual(machine, 0x8664)
    optional_size = unpack('<H', pe + 20)[0]
    optional = pe + 24
    test.assertGreaterEqual(optional_size, 112 + 13 * 8)
    test.assertLessEqual(optional + optional_size, len(data))
    test.assertEqual(unpack('<H', optional)[0], 0x20b)
    directory_count = unpack('<I', optional + 108)[0]
    test.assertGreaterEqual(directory_count, 13)
    test.assertLessEqual(112 + directory_count * 8, optional_size)
    import_rva, import_size = unpack('<II', optional + 112 + 8)
    iat_rva, iat_size = unpack('<II', optional + 112 + 12 * 8)
    test.assertGreater(import_rva, 0)
    test.assertGreaterEqual(import_size, 40)
    test.assertGreater(iat_rva, 0)
    test.assertGreaterEqual(iat_size, 16)

    section_table = optional + optional_size
    ranges = []
    for index in range(sections):
        header = section_table + index * 40
        virtual_size, virtual_rva, raw_size, raw_offset = unpack('<IIII', header + 8)
        test.assertLessEqual(header + 40, len(data))
        test.assertLessEqual(raw_offset + raw_size, len(data))
        ranges.append((virtual_rva, raw_size, raw_offset))

    def locate(rva, size):
        test.assertGreater(rva, 0)
        test.assertGreater(size, 0)
        matches = [raw + rva - start for start, length, raw in ranges
                   if start <= rva and rva + size <= start + length]
        test.assertEqual(len(matches), 1, f'unmapped or ambiguous RVA {rva:#x}')
        return matches[0]

    def cstring(rva):
        offset = locate(rva, 1)
        ends = [raw + length for start, length, raw in ranges
                if start <= rva < start + length]
        end = data.find(b'\0', offset, ends[0])
        test.assertGreaterEqual(end, offset, 'unterminated PE string')
        return data[offset:end]

    import_offset = locate(import_rva, import_size)
    locate(iat_rva, iat_size)
    descriptors = []
    terminated = False
    for offset in range(import_offset, import_offset + import_size - 19, 20):
        descriptor = unpack('<IIIII', offset)
        if not any(descriptor):
            terminated = True
            break
        descriptors.append(descriptor)
    test.assertTrue(terminated, 'missing import descriptor terminator')
    test.assertEqual(len(descriptors), len(expected))
    actual = {}
    for lookup_rva, _, _, name_rva, first_thunk in descriptors:
        dll = cstring(name_rva).lower()
        test.assertNotIn(dll, actual)
        test.assertGreaterEqual(first_thunk, iat_rva)
        test.assertLessEqual(first_thunk + 16, iat_rva + iat_size)
        lookup = locate(lookup_rva, 16)
        thunk = locate(first_thunk, 16)
        entry, lookup_end = unpack('<QQ', lookup)
        iat_entry, iat_end = unpack('<QQ', thunk)
        test.assertEqual(lookup_end, 0)
        test.assertEqual(iat_end, 0)
        test.assertEqual(iat_entry, entry)
        if entry & (1 << 63):
            ordinal = entry & 0xffff
            test.assertEqual(entry, (1 << 63) | ordinal)
            actual[dll] = ordinal
        else:
            test.assertGreater(entry, 0)
            test.assertLess(entry, 1 << 31)
            locate(entry, 3)
            actual[dll] = cstring(entry + 2)
    test.assertEqual(actual, expected)


class CoffPeImportCLI(unittest.TestCase):
    stage = None
    clang = None
    dlltool = None
    lld_link = None
    directory = None

    def run_tool(self, args):
        return subprocess.run(args, capture_output=True, text=True, timeout=30, check=False)

    def assemble(self, assembly, obj, text):
        assembly.write_bytes(text.encode('ascii'))
        process = self.run_tool([self.clang, '--target=x86_64-pc-windows-msvc', '-c',
                                 '-x', 'assembler', str(assembly), '-o', str(obj)])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(obj.is_file(), str(obj))

    def compile_case(self, entry=ENTRY_ASSEMBLY, *, cpp=False):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-import-', dir=self.directory))
        definition = case / 'kernel32.def'
        library = case / 'KERNEL32.lib'
        assembly = case / 'entry.s'
        obj = case / 'entry.obj'
        definition.write_bytes(DEFINITION.encode('ascii'))
        process = self.run_tool([self.dlltool, '-m', 'i386:x86-64', '-d', str(definition),
                                 '-l', str(library)])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(library.is_file(), str(library))
        if cpp:
            source = case / 'entry.cpp'
            source.write_bytes(entry.encode('ascii'))
            process = self.run_tool([self.clang, '--target=x86_64-pc-windows-msvc', '-c',
                                     '-fno-asynchronous-unwind-tables', '-fno-unwind-tables',
                                     '-fno-exceptions', str(source), '-o', str(obj)])
            self.assertEqual(process.returncode, 0, process.stderr)
        else:
            self.assemble(assembly, obj, entry)
        manifest = case / 'objects.txt'
        manifest.write_bytes(b'entry.obj\n')
        return case, manifest, library

    def link(self, manifest, device, output, *libraries):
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
        return process, document

    def test_import_and_missing_library(self):
        case, manifest, library = self.compile_case()
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '.exe')
                process, document = self.link(manifest, device, output, library)
                self.assertEqual(process.returncode, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                self.assertTrue(output.is_file(), str(output))
                check_pe_imports(self, output)

                missing = case / (device + '-no-import.exe')
                self.assertFalse(missing.exists())
                process, document = self.link(manifest, device, missing)
                self.assertNotEqual(process.returncode, 0, document)
                self.assertFalse(document['ok'], document)
                diagnostic = json.dumps(document) + '\n' + process.stderr
                self.assertIn('__imp_ExitProcess', diagnostic)
                self.assertIn('unresolved', diagnostic.lower())
                self.assertFalse(missing.exists())

    def ordinal_case(self, entry, *, cpp=False):
        if not self.lld_link:
            self.skipTest('native ordinal DLL fixture requires --lld-link')
        case, manifest, kernel = self.compile_case(entry, cpp=cpp)
        obj = case / 'ordinal.obj'
        self.assemble(case / 'ordinal.s', obj, ORDINAL_DLL_ASSEMBLY)
        definition = case / 'ordinal.def'
        definition.write_bytes(ORDINAL_LIBRARY_DEFINITION.encode('ascii'))
        dll = case / 'cxordinal.dll'
        library = case / 'cxordinal.lib'
        process = self.run_tool([self.lld_link, '/DLL', '/NOENTRY', '/NODEFAULTLIB',
                                 '/DEF:' + str(definition), '/OUT:' + str(dll),
                                 '/IMPLIB:' + str(library), str(obj)])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(dll.is_file() and library.is_file())
        return case, manifest, kernel, library

    def check_ordinal_case(self, entry, suffix, *, cpp=False):
        case, manifest, kernel, library = self.ordinal_case(entry, cpp=cpp)
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + suffix)
                process, document = self.link(manifest, device, output, kernel, library)
                self.assertEqual(process.returncode, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                check_pe_imports(self, output, {b'kernel32.dll': b'ExitProcess', b'cxordinal.dll': 27})
                print(f'Windows ordinal fixture ready for {device}: {output}')

    def test_native_ordinal_import(self):
        self.check_ordinal_case(ORDINAL_ENTRY_ASSEMBLY, '-ordinal.exe')

    def test_cpp_direct_calls_share_the_import_table(self):
        self.check_ordinal_case(ORDINAL_ENTRY_CPP, '-direct-import.exe', cpp=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage')
    parser.add_argument('clang')
    parser.add_argument('llvm_dlltool')
    parser.add_argument('--lld-link')
    parser.add_argument('--directory', required=True, type=Path)
    args = parser.parse_args()
    CoffPeImportCLI.stage = args.stage
    CoffPeImportCLI.clang = args.clang
    CoffPeImportCLI.dlltool = args.llvm_dlltool
    CoffPeImportCLI.lld_link = args.lld_link
    CoffPeImportCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
