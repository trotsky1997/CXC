#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare actual package inventories with Make and test damaged copies."""
import copy
from pathlib import Path
import shutil
import sys
import tempfile
import tomllib
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "sdk"))
import verify_workspace as verify


class WorkspaceInventory(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.members = tomllib.loads((ROOT / "cx.toml").read_text())["workspace"]["members"]
        cls.files = {k: verify.package_sources(ROOT, k, v) for k, v in cls.members.items()}

    def snapshot(self, *items):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name).resolve()
        for name in items:
            src, path = ROOT / name, root / name
            path.parent.mkdir(exist_ok=True, parents=True)
            if src.is_dir():
                shutil.copytree(src, path)
            else:
                shutil.copyfile(src, path)
        return root

    def test_actual_workspace(self):
        self.assertEqual(verify.check_engine(ROOT, self.files),
                         sum(len(self.files[k]) for k in ("libcxc", "cxclinker", "cxc")))
        verify.runtime_inventory(ROOT)
        verify.check_headers(ROOT)

    def test_wrong_make_inputs(self):
        for package, source, method in (
                ("libcxc", "dev/src/driver/native_cpp2.cpp", list.remove),
                ("cxclinker", "dev/src/native/link/link_input_validation.cpp", list.remove),
                ("cxc-interpreter", "dev/src/interpreter/math_classification_calls.cpp", list.remove),
                ("cxc-repl", "dev/src/interpreter/repl_main.cpp", list.remove),
                ("cxc-gpu-stage", "dev/src/native/link/coff_pe_link.cpp", list.remove),
                ("libcxc", "dev/src/support/memory/compiler_heap.cpp", list.append),
                ("cxclinker", "dev/src/native/link/elf_shared.cpp", list.append),
                ("cxc-gpu-stage", "dev/src/gpu_compile/native_archive_resolution.cpp", list.append),
                ("cxc-gpu-stage", "dev/src/gpu_compile/native_utf8_columns_cpu.cpp", list.append)):
            with self.subTest(package=package, source=source):
                files = copy.deepcopy(self.files)
                method(files[package], source)
                with self.assertRaisesRegex(ValueError, source):
                    verify.check_engine(ROOT, files)

    def test_driver_graph(self):
        folder = self.members["cxc"]
        for before, after in (
                ('name = "cxc"', 'name = "bad"'), ("cpp = 29", "cpp = 23"),
                ('"cxclinker", "libcxc"', '"cxclinker"'), ('"dev/cxc.cpp"', '"../dev/cxc.cpp"'),
                ('"dev/cxc.cpp"', '"dev/cxc.cpp", "dev/cxc.cpp"')):
            with self.subTest(after=after):
                root = self.snapshot(folder, *self.files["cxc"])
                p = root / folder / "cx.toml"
                source = p.read_text()
                self.assertIn(before, source)
                p.write_text(source.replace(before, after, 1))
                with self.assertRaisesRegex(ValueError, "cxc:"):
                    verify.package_sources(root, "cxc", folder)

    def test_native_only_cross_assignment(self):
        root = self.snapshot("cx.toml", "sdk/packages", "sdk/runtime")
        p = root / "sdk/packages/cxlibc/cx.toml"
        first = '"' + self.files["cxlibc"][0] + '"'
        src = p.read_text()
        self.assertIn(first, src)
        p.write_text(src.replace(first, '"sdk/runtime/native_platform_linux.cpp", ' + first))
        with self.assertRaisesRegex(ValueError, "Native-only.*native_platform_linux"):
            verify.runtime_inventory(root)

    def test_unassigned(self):
        root = self.snapshot("cx.toml", "sdk/packages", "sdk/runtime")
        (root / "sdk/runtime/unclassified.cpp").touch()
        with self.assertRaisesRegex(ValueError, "unassigned.*unclassified"):
            verify.runtime_inventory(root)

    def test_missing_or_linked(self):
        root = self.snapshot("cx.toml", "sdk/packages", "sdk/runtime")
        native = root / "sdk/runtime/native_output.cpp"
        native.unlink()
        with self.assertRaisesRegex(FileNotFoundError, "native_output.cpp"):
            verify.runtime_inventory(root)
        native.symlink_to("host.cpp")
        with self.assertRaisesRegex(ValueError, "ordinary SDK input"):
            verify.runtime_inventory(root)

    def test_overlay(self):
        root = self.snapshot("sdk/libstdcxx/cxlib", "sdk/runtime/include/cx")
        overlay = root / "sdk/libstdcxx/cxlib"
        (overlay / "fstream").rename(overlay / "unknown")
        with self.assertRaisesRegex(ValueError, "standard overlays"):
            verify.check_headers(root)


if __name__ == "__main__":
    unittest.main(verbosity=2)
