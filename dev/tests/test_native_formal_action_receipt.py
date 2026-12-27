#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Actual process/receipt transactions, not synthetic compiler proof."""
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

from native_formal_action_receipt import ActionLedger, ActionReceiptError


class ReceiptTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "input"
        self.source.write_bytes(b"selected source")
        self.executable = str(Path(sys.executable).resolve(strict=True))

    def command(self, text, *args):
        return [self.executable, "-c", text, *map(str, args)]

    def ledger(self, name, prior=None):
        return ActionLedger(self.root / name, resume_from=prior)

    def row(self, ledger, label):
        return json.loads((ledger.directory / "formal-actions.json").read_text())["actions"][label]

    def test_actual_observation_and_missing_only_resume(self):
        first = self.ledger("first")
        obj = first.directory / "actual.obj"
        argv = self.command("import pathlib,sys; pathlib.Path(sys.argv[1]).write_bytes(b'object'); print('actual')", obj)
        rec = first.run("compile", argv, inputs=[self.source], outputs=[obj])
        self.assertEqual((rec["rc"], rec["status"]), (0, "executed"))
        self.assertGreater(rec["elapsedNs"], 0)
        first.observe("compile", "observed", "fixture-specific check only")
        self.assertEqual(self.row(first, "compile")["status"], "observed")
        previous = (first.directory / "formal-actions.json").read_bytes()
        raw = (first.directory / "compile.stdout").read_bytes()
        self.assertEqual(raw, b"actual\n")
        retry = self.ledger("resume", first.directory)
        with self.assertRaises(ActionReceiptError):
            retry.run("compile", argv, inputs=[self.source], outputs=[])
        retry.retain("compile", argv, inputs=[self.source], outputs=[obj])
        self.assertEqual(self.row(retry, "compile")["retainedFrom"], str(first.directory))
        retry.observe("compile", "observed")
        retry.run("missing", self.command("print('missing-only')"), inputs=[self.source])
        retry.observe("missing", "pending", "no semantic validator")
        self.assertEqual((first.directory / "formal-actions.json").read_bytes(), previous)
        self.assertEqual((first.directory / "compile.stdout").read_bytes(), raw)
        self.assertFalse((retry.directory / "compile.stdout").exists())
        self.assertEqual((retry.directory / "missing.stdout").read_bytes(), b"missing-only\n")

    def test_actual_refusal_is_not_admission(self):
        ledger = self.ledger("refusal")
        report = ledger.directory / "safety"
        obj = ledger.directory / "missing.o"
        argv = self.command("import pathlib,sys; pathlib.Path(sys.argv[1]).write_bytes(b'actual refused'); sys.exit(1)", report)
        ledger.run("strict", argv, inputs=[self.source], outputs=[report], absent=[obj], expected_rc=1)
        with self.assertRaises(ActionReceiptError):
            ledger.observe("strict", "admitted")
        ledger.observe("strict", "expected-refusal", "actual compiler refusal, pending proof")
        self.assertEqual(self.row(ledger, "strict")["status"], "expected-refusal")
        self.assertFalse(obj.exists())

    def test_mismatch_preserves_raw_and_stops(self):
        ledger = self.ledger("mismatch")
        argv = self.command("import sys; print('observed'); print('diagnostic',file=sys.stderr); sys.exit(3)")
        with self.assertRaises(ActionReceiptError):
            ledger.run("compile", argv, inputs=[self.source], expected_rc=0)
        row = self.row(ledger, "compile")
        self.assertEqual((row["status"], row["rc"]), ("failed-process", 3))
        self.assertEqual((ledger.directory / "compile.stdout").read_bytes(), b"observed\n")
        self.assertEqual((ledger.directory / "compile.stderr").read_bytes(), b"diagnostic\n")
        with self.assertRaises(ActionReceiptError):
            ledger.run("compile", argv, inputs=[self.source])
        with self.assertRaises(ActionReceiptError):
            ledger.observe("compile", "observed")

    def test_missing_output_and_unexpected_output(self):
        ledger = self.ledger("output-contract")
        obj = ledger.directory / "required.o"
        with self.assertRaises(ActionReceiptError):
            ledger.run("missing", self.command("print('no artifact')"), inputs=[self.source], outputs=[obj])
        self.assertEqual(self.row(ledger, "missing")["status"], "output-contract-mismatch")
        refused = ledger.directory / "unexpected.o"
        argv = self.command("import pathlib,sys; pathlib.Path(sys.argv[1]).write_bytes(b'unexpected');sys.exit(1)", refused)
        with self.assertRaises(ActionReceiptError):
            ledger.run("unexpected", argv, inputs=[self.source], absent=[refused], expected_rc=1)
        self.assertEqual(self.row(ledger, "unexpected")["status"], "output-contract-mismatch")
        self.assertTrue(refused.is_file())

    def test_timeout_retains_partial_output(self):
        ledger = self.ledger("timeout")
        argv = self.command("import time; print('start',flush=True); time.sleep(10)")
        with self.assertRaises(ActionReceiptError):
            ledger.run("slow", argv, inputs=[self.source], timeout=1)
        row = self.row(ledger, "slow")
        self.assertEqual(row["status"], "timeout")
        self.assertIsNone(row["rc"])
        self.assertGreater(row["elapsedNs"], 0)
        self.assertEqual((ledger.directory / "slow.stdout").read_bytes(), b"start\n")

    def test_retained_arg_input_and_raw_mismatch(self):
        ledger = self.ledger("prior")
        argv = self.command("print('original')")
        ledger.run("one", argv, inputs=[self.source])
        ledger.observe("one", "observer-failed", "fixture-specific predicate")
        retry = self.ledger("wrong-argv", ledger.directory)
        with self.assertRaises(ActionReceiptError):
            retry.retain("one", self.command("print('other')"), inputs=[self.source])
        retry = self.ledger("changed-input", ledger.directory)
        self.source.write_bytes(b"changed source!")
        with self.assertRaises(ActionReceiptError):
            retry.retain("one", argv, inputs=[self.source])
        # A fresh action with exact input identity, then remove its raw output.
        ledger = self.ledger("prior2")
        ledger.run("one", argv, inputs=[self.source])
        os.unlink(ledger.directory / "one.stdout")
        retry = self.ledger("missing-raw", ledger.directory)
        with self.assertRaises(ActionReceiptError):
            retry.retain("one", argv, inputs=[self.source])
        self.assertFalse((retry.directory / "one.stdout").exists())

    def test_observer_fail_is_not_process_fail(self):
        ledger = self.ledger("observer")
        argv = self.command("print('actual')")
        ledger.run("actual", argv, inputs=[self.source])
        with self.assertRaises(ActionReceiptError):
            ledger.observe("actual", "expected-refusal")
        ledger.observe("actual", "observer-failed", "actual rc0, observer mismatch")
        self.assertEqual((self.row(ledger,"actual")["status"], self.row(ledger,"actual")["rc"]),
                         ("observer-failed", 0))


if __name__ == "__main__":
    unittest.main()
