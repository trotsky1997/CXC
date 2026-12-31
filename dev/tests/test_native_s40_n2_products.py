#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the S40 product log classifier independently of a bootstrap."""
import json
from pathlib import Path
import tempfile
import unittest

from native_s40_n2_products_cli import collect


ACTION = {"argv": ["cxc", "-c", "unit.cpp"], "rc": 0, "stdout": "", "stderr": ""}


class ProductRecordTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        obj = self.root / "unit.o"
        obj.write_bytes(b"object")
        (self.root / "unit.app").write_bytes(b"app")
        diag = {"schema": "cxc.native-diagnostic-facts.v1", "diagnosticCount": 0,
                "source": "unit.cpp", "accepted": True}
        self.sidecars = {
            "unit.deps.json": {"schema": "cxc.native-tu-dependencies.v1", "source": "unit.cpp",
                               "object": str(obj), "objectBytes": 6, "inputs": []},
            "unit.proof.json": {"schema": "cxc.native-link-facts.v1", "proof": {"executableBytes": 3}},
            "unit.diag.json": diag,
            "reject.diagnostics.json": dict(diag, accepted=False, diagnosticCount=1),
            "unit.module.json": {"schema": "cxc.native-ordinary-module.v1", "module": "unit"},
            "comparison.json": {"23": {"passed": True}},
        }

    def write(self, name, record):
        path = self.root / name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_text(json.dumps(record))
        return path

    def reject(self, name, record):
        path = self.write(name, record)
        try:
            with self.assertRaises(RuntimeError) as raised:
                collect(self.root)
            self.assertIn(str(path), str(raised.exception))
        finally:
            path.unlink()

    def test_index_keeps_fact_and_action_roles_distinct(self):
        for name, record in self.sidecars.items():
            self.write(name, record)
        self.write("unit.json", ACTION)
        self.write("main-host.json", {"argv": ["g++", "main.cpp"], "runner": [], "rc": 42})
        index = collect(self.root)
        self.assertEqual([a["exitCode"] for a in index["actions"]], [42, 0])
        self.assertEqual(index["actions"][1]["argv"], ACTION["argv"])
        self.assertEqual([a["bytes"] for a in index["compiled"]], [6])
        self.assertEqual([a["bytes"] for a in index["images"]], [3])
        self.assertEqual([a["accepted"] for a in index["diagnostics"]], [False, True])

    def test_reserved_files_cannot_be_actions(self):
        for name, record in self.sidecars.items():
            for extra in ({"argv": ["cxc"]}, {"rc": 0}, ACTION):
                with self.subTest(name=name, keys=tuple(extra)):
                    self.reject(name, {**record, **extra})
            self.reject(name, ACTION)

    def test_inconsistent_fact_identity(self):
        deps = self.sidecars["unit.deps.json"]
        proof = self.sidecars["unit.proof.json"]
        self.reject("unit.deps.json", proof)
        self.reject("unit.proof.json", deps)
        self.reject("unit.deps.json", dict(deps, proof=proof["proof"]))
        self.reject("unit.proof.json", dict(proof, diagnosticCount=0))
        self.reject("other.json", deps)
        self.reject("other.json", {**proof, **ACTION})
        self.reject("other.json", dict(ACTION, inputs=[]))

    def test_contract_signal_actions_have_no_argv(self):
        signal_codes = [132, -4, 132, 134]
        for n, code in enumerate(signal_codes, 1):
            self.write(f"function_contracts/26/violation-{n}-run.json", {"rc": code, "stderr": ""})
        runs = collect(self.root / "function_contracts")["actions"]
        self.assertEqual([(a["argv"], a["exitCode"]) for a in runs], [(None, code) for code in signal_codes])
        self.reject("function_contracts/26/violation-1-run.json", ACTION)
        for name in ("other.json", "function_contracts/29/violation-1-run.json",
                     "function_contracts/26/violation-5-run.json", "other/26/violation-1-run.json"):
            self.reject(name, {"rc": 132, "stderr": ""})

    def test_malformed_action(self):
        for value in ([], {}, {"rc": 0}, {"argv": ["cxc"]}, dict(ACTION, rc=False),
                      dict(ACTION, argv=[]), dict(ACTION, argv="cxc"), dict(ACTION, argv=["cxc", 5])):
            self.reject("unit.json", value)
        (self.root / "unit.json").write_text(
            '{"argv":["cxc"],"rc":1,"rc":0,"stdout":"","stderr":""}')
        with self.assertRaisesRegex(RuntimeError, "duplicate JSON key"):
            collect(self.root)


if __name__ == "__main__":
    unittest.main()
