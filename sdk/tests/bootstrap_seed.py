#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check private SDK rebinding and interrupted staging without compiling GCC."""
import json
from pathlib import Path
import runpy
import sys
import tempfile
import unittest


SDK = Path(__file__).resolve().parents[1]
BOOT = runpy.run_path(str(SDK / "bootstrap.py"))
FULL = runpy.run_path(str(SDK / "bootstrap_full.py"))
INPUT = Path("lib/cxc-bootstrap/inputs.json")
INDEX = Path("share/cxc/sdk.json")
TRIPLE = "x86_64-pc-linux-gnu"
FRONTEND = f"libexec/gcc/{TRIPLE}/17.0.0/cc1plus"


def write(root, rel, text):
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    return path


@unittest.skipUnless(sys.platform.startswith("linux"), "full hosted bootstrap is Linux-only")
class Producer(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="CX private producer ")
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name).resolve()
        self.sdk = self.work / "producer"
        self.current = self.work / "linux"
        self.target = self.current / "stage/opt/cxc"
        self.backup = self.current / "engine/previous-gnu"
        self.backup.parent.mkdir(parents=True)
        self.header = "include/c++/17.0.0/cx/older.hpp"
        names = ["bin/cxc", "bin/cxc-native", FRONTEND, self.header,
                 "share/cxc/gcc-source.json", str(INPUT)]
        files = {name: BOOT["sha"](write(self.sdk, name, "original " + name)) for name in names}
        self.before = dict(schema="cxc.sdk.v1", host="linux", version="0.0.1",
                           triple=TRIPLE, frontend=FRONTEND, files=files)
        write(self.sdk, INDEX, json.dumps(self.before))
        write(self.target, INPUT, "new inputs")
        write(self.target, "include/c++/17.0.0/cx/added.hpp", "new header")

    def bind(self):
        BOOT["rebind_producer"](self.sdk, self.target, self.backup)

    def test_version_skew(self):
        self.bind()
        actual = json.loads((self.sdk / INDEX).read_bytes())
        expected = self.before
        expected["files"][str(INPUT)] = BOOT["sha"](self.target / INPUT)
        self.assertEqual(actual, expected)
        self.assertEqual((self.backup / INPUT.name).read_text(), "original " + str(INPUT))
        self.assertEqual((self.sdk / INPUT).read_text(), "new inputs")
        self.assertFalse((self.sdk / self.header).with_name("added.hpp").exists())

    def test_changed_input(self):
        write(self.sdk, self.header, "changed")
        with self.assertRaisesRegex(ValueError, "changed producer input"):
            self.bind()
        self.assertFalse(self.backup.exists())
        self.assertEqual(json.loads((self.sdk / INDEX).read_bytes()), self.before)

    def test_missing_frontend_entry(self):
        del self.before["files"][FRONTEND]
        write(self.sdk, INDEX, json.dumps(self.before))
        with self.assertRaisesRegex(ValueError, "unexpected producer inventory"):
            self.bind()
        self.assertFalse(self.backup.exists())

    def test_reject_link_before_rebinding(self):
        (self.target / INPUT).with_name("link").symlink_to(self.sdk / self.header)
        with self.assertRaisesRegex(ValueError, "unexpected link"):
            self.bind()
        self.assertFalse(self.backup.exists())

    def test_resume_keeps_hosted_objects(self):
        obj = write(self.current, "build/gcc/decl.o", "compiled")
        FULL["preserve_interrupted"](self.current, self.sdk)
        saved, = self.current.glob("interrupted-*")
        self.assertTrue((saved / "engine").is_dir())
        self.assertTrue((saved / "stage/opt/cxc" / INPUT).is_file())
        self.assertEqual((saved / "producer" / INDEX).read_text(), json.dumps(self.before))
        self.assertFalse(self.sdk.exists())
        self.assertEqual(obj.read_text(), "compiled")
        FULL["preserve_interrupted"](self.current, self.sdk)
        self.assertEqual(list(self.current.glob("interrupted-*")), [saved])

    def test_resume_preflights_all_paths(self):
        (self.current / "stage").rename(self.work / "other")
        (self.current / "stage").symlink_to(self.work / "other", target_is_directory=True)
        with self.assertRaisesRegex(ValueError, "unexpected bootstrap tree"):
            FULL["preserve_interrupted"](self.current, self.sdk)
        self.assertTrue(self.sdk.is_dir())
        self.assertTrue(self.backup.parent.is_dir())
        self.assertFalse(list(self.current.glob("interrupted-*")))


if __name__ == "__main__":
    unittest.main(verbosity=2)
