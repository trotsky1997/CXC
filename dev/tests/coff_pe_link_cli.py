"""Source-only COFF PE linker integration test.

Usage:
    python coff_pe_link_cli.py STAGE_EXECUTABLE CLANG --directory DIRECTORY
    python coff_pe_link_cli.py --run-image PATH_TO_EXPOSED_EXE

The generated case is retained beneath DIRECTORY for a Windows runtime pass.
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


class CoffPeLinkCLI(unittest.TestCase):
    stage = None
    clang = None
    directory = None

    def compile_case(self):
        self.directory.mkdir(parents=True, exist_ok=True)
        case = Path(tempfile.mkdtemp(prefix='coff-pe-link-', dir=self.directory))
        for stem, source in (('entry', ENTRY_ASSEMBLY), ('callee', CALLEE_ASSEMBLY)):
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
        manifest = case / 'objects.txt'
        manifest.write_bytes(b'entry.obj\ncallee.obj\n')
        return case, manifest

    def link(self, manifest, device, symbol, output):
        process = subprocess.run(
            [self.stage, 'coff-link-exe', str(manifest), '--device', device,
             '--symbol', symbol, '--output', str(output)],
            capture_output=True, text=True, timeout=30, check=False,
        )
        self.assertTrue(process.stdout, process.stderr)
        document = json.loads(process.stdout)
        self.assertEqual(document['schema'], 'cxc.gpu-stage.v1')
        self.assertEqual(document['stage'], 'coff-link-exe')
        self.assertEqual(document['requested'], device)
        return process.returncode, document

    def test_link_and_missing_entry(self):
        case, manifest = self.compile_case()
        for device in ('cpu', 'gpu'):
            with self.subTest(device=device):
                output = case / (device + '.exe')
                code, document = self.link(manifest, device, 'cxc_entry', output)
                self.assertEqual(code, 0, document)
                self.assertTrue(document['ok'], document)
                self.assertEqual(document['device'], device)
                relocations = document['relocations']
                count = len(relocations) if isinstance(relocations, list) else relocations
                self.assertGreater(count, 0)
                self.assertTrue(output.is_file(), str(output))
                self.assertGreater(output.stat().st_size, 0)

                missing_output = case / (device + '-missing.exe')
                self.assertFalse(missing_output.exists())
                code, document = self.link(manifest, device, 'cxc_missing_entry', missing_output)
                self.assertNotEqual(code, 0, document)
                self.assertFalse(document['ok'], document)
                self.assertFalse(missing_output.exists())


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('stage', nargs='?')
    parser.add_argument('clang', nargs='?')
    parser.add_argument('--directory', type=Path)
    parser.add_argument('--run-image', type=Path)
    args = parser.parse_args()
    if args.run_image is not None:
        if args.stage or args.clang or args.directory is not None:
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
    if not args.stage or not args.clang or args.directory is None:
        parser.error('provide STAGE_EXECUTABLE CLANG --directory DIRECTORY')
    CoffPeLinkCLI.stage = args.stage
    CoffPeLinkCLI.clang = args.clang
    CoffPeLinkCLI.directory = args.directory.resolve()
    unittest.main(argv=[__file__])


if __name__ == '__main__':
    main()
