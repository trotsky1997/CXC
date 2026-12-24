"""Source-only COFF PE archive linker integration test.

Usage:
    python coff_pe_archive_link_cli.py STAGE_EXECUTABLE CLANG LLVM_AR --directory DIRECTORY
    python coff_pe_archive_link_cli.py --run-image PATH_TO_EXPOSED_EXE

Generated images are retained in a fresh directory beneath DIRECTORY.
"""

import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ENTRY_ASSEMBLY = """\
.text
.globl cxc_entry
.def cxc_entry; .scl 2; .type 32; .endef
cxc_entry:
    subq $40, %rsp
    callq cxc_value
    addq $40, %rsp
    retq
"""

CALLEE_ASSEMBLY = """\
.text
.globl cxc_value
.def cxc_value; .scl 2; .type 32; .endef
cxc_value:
    movl cxc_initialized_value(%rip), %eax
    retq

.data
.p2align 2
.globl cxc_initialized_value
cxc_initialized_value:
    .long 73
"""

UNUSED_ASSEMBLY = """\
.text
.globl cxc_unused
.def cxc_unused; .scl 2; .type 32; .endef
cxc_unused:
    subq $40, %rsp
    callq cxc_deliberately_unresolved
    addq $40, %rsp
    retq
"""


class CoffPeArchiveLinkCLI(unittest.TestCase):
    stage = None
    clang = None
    llvm_ar = None
    directory = None

    def compile_case(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-archive-link-', dir=self.directory))
        for stem, source in (
            ('entry', ENTRY_ASSEMBLY),
            ('callee', CALLEE_ASSEMBLY),
            ('unused', UNUSED_ASSEMBLY),
        ):
            assembly = case / (stem + '.s')
            obj = case / (stem + '.obj')
            assembly.write_bytes(source.encode('ascii'))
            process = subprocess.run(
                [self.clang, '--target=x86_64-pc-windows-msvc', '-c',
                 '-x', 'assembler', str(assembly), '-o', str(obj)],
                capture_output=True, text=True, timeout=30, check=False,
            )
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertTrue(obj.is_file(), str(obj))

        archive = case / 'values.lib'
        process = subprocess.run(
            [self.llvm_ar, '--format=coff', 'rcs', archive.name,
             'callee.obj', 'unused.obj'],
            cwd=case, capture_output=True, text=True, timeout=30, check=False,
        )
        self.assertEqual(process.returncode, 0, process.stderr)
        self.assertTrue(archive.is_file(), str(archive))
        with archive.open('rb') as stream:
            self.assertEqual(stream.read(8), b'!<arch>\n')

        forward = case / 'objects.txt'
        forward.write_bytes(b'entry.obj\nvalues.lib\n')
        reverse = case / 'reversed.txt'
        reverse.write_bytes(b'values.lib\nentry.obj\n')
        return case, forward, reverse

    def link(self, manifest, device, output):
        process = subprocess.run(
            [self.stage, 'coff-link-exe', str(manifest), '--device', device,
             '--symbol', 'cxc_entry', '--output', str(output)],
            capture_output=True, text=True, timeout=30, check=False,
        )
        self.assertTrue(process.stdout, process.stderr)
        document = json.loads(process.stdout)
        self.assertEqual(document['schema'], 'cxc.gpu-stage.v1')
        self.assertEqual(document['stage'], 'coff-link-exe')
        self.assertEqual(document['requested'], device)
        return process.returncode, document

    def test_archive_member_selection_and_order(self):
        case, forward, reverse = self.compile_case()
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '.exe')
                code, document = self.link(forward, device, output)
                self.assertEqual(code, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                self.assertEqual(document['archiveMembers'], 1, document)
                self.assertTrue(output.is_file(), str(output))
                self.assertGreater(output.stat().st_size, 0)

                reversed_output = case / (device + '-reversed.exe')
                self.assertFalse(reversed_output.exists())
                code, document = self.link(reverse, device, reversed_output)
                self.assertNotEqual(code, 0, document)
                self.assertFalse(document['ok'], document)
                self.assertFalse(reversed_output.exists())


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage', nargs='?')
    parser.add_argument('clang', nargs='?')
    parser.add_argument('llvm_ar', nargs='?')
    parser.add_argument('--directory', type=Path)
    parser.add_argument('--run-image', type=Path)
    args = parser.parse_args()
    if args.run_image is not None:
        if args.stage or args.clang or args.llvm_ar or args.directory is not None:
            parser.error('--run-image must be used alone')
        if os.name != 'nt':
            parser.error('--run-image requires Windows')
        image = args.run_image.resolve(strict=True)
        if not image.is_file():
            parser.error('--run-image must name a file')
        process = subprocess.run([str(image)], shell=False, timeout=15, check=False)
        if process.returncode != 73:
            raise SystemExit('Expected exit code 73, got ' + str(process.returncode))
        return
    if not args.stage or not args.clang or not args.llvm_ar or args.directory is None:
        parser.error('provide STAGE_EXECUTABLE CLANG LLVM_AR --directory DIRECTORY')
    CoffPeArchiveLinkCLI.stage = args.stage
    CoffPeArchiveLinkCLI.clang = args.clang
    CoffPeArchiveLinkCLI.llvm_ar = args.llvm_ar
    CoffPeArchiveLinkCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
