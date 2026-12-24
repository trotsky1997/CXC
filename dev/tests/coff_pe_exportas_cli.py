"""Source-only COFF PE EXPORTAS integration test.

Usage:
    python coff_pe_exportas_cli.py STAGE_EXECUTABLE CLANG LLVM_DLLTOOL --directory DIRECTORY --lld-link LLD_LINK

Generated images are retained beneath DIRECTORY for the native Windows runner:
    python coff_pe_link_cli.py --run-image PATH_TO_EXPOSED_EXE
"""

import argparse
from pathlib import Path
import struct
import unittest

import coff_pe_import_cli as sibling


EXPORTAS_DEFINITION = 'LIBRARY cxexportas.dll\nEXPORTS\n    cx_answer\n'
EXPORTAS_ENTRY_CPP = """\
extern "C" int local_alias();
extern "C" int (*__imp_local_alias)();
extern "C" void ExitProcess(unsigned int);

extern "C" int cxc_entry() {
    const int direct = local_alias();
    const int indirect = __imp_local_alias();
    ExitProcess(direct == indirect ? static_cast<unsigned int>(direct) : 1);
    return 0;
}
"""


def import_archive(symbol, dll, name_type, export_name=None):
    """Make a regular ar archive containing one AMD64 short import object."""
    fields = (symbol, dll, export_name) if name_type == 4 else (symbol, dll)
    strings = b''.join(value.encode('ascii') + b'\0' for value in fields)
    header = struct.pack('<HHHHIIHH', 0, 0xffff, 0, 0x8664, 0,
                         len(strings), 0, name_type << 2)
    payload = header + strings
    fields = ('alias.obj/', '0', '0', '0', '100644', str(len(payload)))
    widths = (16, 12, 6, 6, 8, 10)
    member_header = ''.join(value.ljust(width) for value, width in zip(fields, widths))
    member_header = (member_header + '`\n').encode('ascii')
    padding = b'\n' if len(payload) & 1 else b''
    return b'!<arch>\n' + member_header + payload + padding


class CoffPeExportAsCLI(unittest.TestCase):
    stage = None
    clang = None
    dlltool = None
    lld_link = None
    directory = None

    run_tool = sibling.CoffPeImportCLI.run_tool
    assemble = sibling.CoffPeImportCLI.assemble
    compile_case = sibling.CoffPeImportCLI.compile_case
    link = sibling.CoffPeImportCLI.link

    def exercise_alias(self, public, name_type, suffix):
        entry = EXPORTAS_ENTRY_CPP.replace('local_alias();', f'local_alias() __asm__("{public}");', 1)
        entry = entry.replace('(*__imp_local_alias)();', f'(*__imp_local_alias)() __asm__("__imp_{public}");')
        case, manifest, kernel = self.compile_case(entry, cpp=True)
        obj = case / 'answer.obj'
        self.assemble(case / 'answer.s', obj, sibling.ORDINAL_DLL_ASSEMBLY)
        definition = case / 'answer.def'
        definition.write_bytes(EXPORTAS_DEFINITION.encode('ascii'))
        dll = case / 'cxexportas.dll'
        linker_library = case / 'cxexportas-native.lib'
        process = self.run_tool([self.lld_link, '/DLL', '/NOENTRY', '/NODEFAULTLIB',
                                 '/DEF:' + str(definition), '/OUT:' + str(dll),
                                 '/IMPLIB:' + str(linker_library), str(obj)])
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(dll.is_file(), str(dll))
        self.assertTrue(linker_library.is_file(), str(linker_library))

        library = case / 'cxexportas.lib'
        library.write_bytes(import_archive(public, 'cxexportas.dll', name_type, 'cx_answer'))
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '-' + suffix + '.exe')
                process, document = self.link(manifest, device, output, kernel, library)
                self.assertEqual(process.returncode, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                self.assertTrue(output.is_file(), str(output))
                sibling.check_pe_imports(self, output, {
                    b'kernel32.dll': b'ExitProcess', b'cxexportas.dll': b'cx_answer'})
                print(f'Windows {suffix} fixture ready for {device}: {output}')

    def test_exportas_direct_and_import_pointer(self):
        self.exercise_alias('local_alias', 4, 'exportas')

    def test_no_prefix(self):
        self.exercise_alias('_cx_answer', 2, 'noprefix')

    def test_undecorate(self):
        self.exercise_alias('_cx_answer@0', 3, 'undecorate')


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage')
    parser.add_argument('clang')
    parser.add_argument('llvm_dlltool')
    parser.add_argument('--lld-link', required=True)
    parser.add_argument('--directory', required=True, type=Path)
    args = parser.parse_args()
    CoffPeExportAsCLI.stage = args.stage
    CoffPeExportAsCLI.clang = args.clang
    CoffPeExportAsCLI.dlltool = args.llvm_dlltool
    CoffPeExportAsCLI.lld_link = args.lld_link
    CoffPeExportAsCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
