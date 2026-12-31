#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Negative controls for the replayable Strict source inventory."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_strict_inventory as inv


class Inventory(unittest.TestCase):
    def setUp(self):
        self.row = dict(id="entry/cxc_native", relative="dev/cppgm.cpp", flags=["-Dmain=cxc_native_main"],
                        sha256=inv.hashlib.sha256(b"one\r\n").hexdigest(), sourceBytes=5)
        self.rows = [self.row]

    def test_flags_and_path(self):
        self.assertEqual(self.row, inv.clean_row(self.row))
        for change in (dict(id="entry/../entry"), dict(flags=[]), dict(relative="other.cpp")):
            with self.assertRaises(ValueError):
                inv.clean_row(dict(self.row, **change))

    def test_content_and_order(self):
        raw = b"git-object blob 5\none\r\n\n"
        for data in (raw, raw[:-1], raw + raw, raw.replace(b"one", b"two"), raw.replace(b"blob", b"tree")):
            with mock.patch.object(inv, "git", return_value=data):
                if data == raw:
                    inv.verify_blobs(None, "HEAD", self.rows)
                else:
                    with self.assertRaises(ValueError):
                        inv.verify_blobs(None, "HEAD", self.rows)

    def test_closed_membership(self):
        with self.assertRaises(ValueError):
            inv.compare(self.rows, [], {})
        with self.assertRaises(ValueError):
            inv.compare(self.rows, self.rows * 2, {})
        with self.assertRaises(ValueError):
            inv.compare(self.rows, [dict(self.row, sha256="0" * 64)], {})

    def test_history(self):
        item = dict(self.row, sha256="0" * 64)
        edit = [{"commit": "abc", "subject": "reason"}]
        history = {item["relative"]: edit}
        self.assertEqual(inv.compare(self.rows, [item], history)[0]["kind"], "changed")
        self.assertEqual(inv.compare([], self.rows, history)[0]["kind"], "added")
        self.assertEqual(inv.compare(self.rows, self.rows, {}), [])

    def test_wrong_evidence(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d).resolve() / "receipt.json"
            path.write_text('{"status":"accepted"}')
            with self.assertRaises(ValueError):
                inv.released(None, inv.RELEASES[0], path)
            with self.assertRaises(ValueError):
                inv.refusal_snapshot(path.parent, self.rows)


if __name__ == "__main__":
    unittest.main()
