#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Unit controls for scheduling and replay. No compiler or physical proof claimed."""
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "sdk"))
import native_self_bootstrap as sdk


def write(path, raw):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(raw)


class PairTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.home = Path(self.tmp.name).resolve()
        self.root = self.home / "source"
        self.out = self.home / "generation1"
        self.compiler = self.home / "sdk/bin/cxc"
        self.sysroot = self.home / "sdk/sysroot"
        self.sysroot.mkdir(parents=True)
        write(self.compiler, b"unit")
        manifest = dict(schema="cxc.sdk.v1", frontend="bin/cxc", sysroot="sysroot", files={"bin/cxc": {}})
        write(self.home / "sdk/share/cxc/sdk.json", json.dumps(manifest).encode())
        self.ident = sdk.strict_identity(self.compiler, self.sysroot, "freestanding-runtime", self.out)
        self.base = sdk.base_command(self.compiler, self.sysroot, self.ident["sdkComponent"])
        self.items = []
        for name in (*sdk.PARSER_IDS, "other"):
            path = self.root / sdk.source_relative(name)
            write(path, name.encode())
            self.items.append(dict(id=name, source=str(path), sha256=sdk.sha256(path), flags=[]))
        self.shared = self.root / "dev/src/header.hpp"
        write(self.shared, b"1")
        self.rc = 0
        self.skip = None
        self.processes = []
        # Only subprocess execution and the deep compiler/ELF proof are mock
        # boundaries. Commands, files, physical inputs, hashes and replay are real.
        for target, method in ((sdk.subprocess, self.compile), (sdk, self.evidence)):
            active = patch.object(target, "run" if target is sdk.subprocess else "checked_evidence", method)
            active.start()
            self.addCleanup(active.stop)

    def evidence(self, policy, summary, diag, dep, source, obj, *, reserved=()):
        return (obj.read_bytes() == source.encode() and diag["source"] == dep["source"] == source and
                dep["object"] == str(obj) and summary.get("export", "").encode() not in reserved)

    def emit(self, path, directory):
        if path == self.skip:
            return
        unit = Path(path)
        obj = directory / "unit.obj"
        self.assertTrue(directory.is_dir())
        write(obj, path.encode())
        s = dict(kind="summary")
        for i, item in enumerate(self.items[:2]):
            if path == item["source"]:
                s.update(parserUnitRole=("caller", "parser")[i], parserUnitExternal=("parse_symbol", "")[i],
                         parserUnitFunctions=[dict(binding=1, name=("forward_symbol", "parse_symbol")[i])])
        write(directory / "safety.jsonl", ('{"kind":"policy"}\n' + json.dumps(s) + "\n").encode())
        write(directory / "diagnostics.json", json.dumps(dict(source=path)).encode())
        inputs = []
        for f in (unit, getattr(self, "substitute", {}).get(path, self.shared)):
            st = f.stat()
            inputs.append(dict(path=str(f), bytes=st.st_size, sha256=sdk.sha256(f), device=st.st_dev, inode=st.st_ino))
        dep = dict(inputs=inputs, inputBytes=sum(r["bytes"] for r in inputs), inputIdentities=len(inputs),
                   source=path, object=str(obj), cacheable=True, volatileTime=False, resourceEmbed=False)
        write(directory / "dependencies.json", json.dumps(dep).encode())

    def compile(self, argv, **kwargs):
        if "--version" in argv:
            version = dict(backend="native", frontend="CXCfronted", inProcess=True, executable=str(self.compiler))
            return subprocess.CompletedProcess(argv, 0, json.dumps(version).encode(), b"")
        self.processes.append(argv)
        self.assertEqual(argv[-4::2], ["-c", "-o"])
        if not self.rc or self.skip:
            index = argv.index("--strict")
            if argv[index + 1].startswith("--strict-provider="):
                source, where = argv[index + 1:index + 3]
                self.emit(source.split("=", 1)[1], Path(where.split("=", 1)[1]))
            self.emit(argv[-3], Path(argv[-1]).parent)
        return subprocess.CompletedProcess(argv, self.rc, b"one process", b"trace")

    def pair(self):
        return sdk.compile_native_pair(self.root, self.base, self.out, *self.items[:2], identity=self.ident)

    def valid(self, rows):
        return sdk.verify_strict_pair(self.root, self.out, *rows, identity=self.ident)

    def replay(self, items, rows):
        n = len(rows)
        state = dict(self.ident, actions=rows, accepted=n, attempted=n, notAttempted=0)
        return sdk.checked_strict_actions(self.root, self.out, items, state, self.ident)

    def test_pair(self):
        rows = self.pair()
        self.assertTrue(all(row["accepted"] for row in rows))
        self.assertTrue(self.valid(rows))
        self.assertEqual(len(self.processes), 1)
        argv, = self.processes
        first, second = [Path(row["object"]).parent for row in rows]
        self.assertEqual(argv[argv.index("--strict"):][:4],
                         ["--strict", "--strict-provider=" + self.items[1]["source"],
                          "--strict-provider-dir=" + str(second), "--safety-report=" + str(first / "safety.jsonl")])
        for row in rows:
            self.assertEqual(row["argv"], argv)
            self.assertEqual(row["stdout"], str(first / "compile.stdout"))
            self.assertEqual(row["strictPairSha256"], sdk.sha256(first / "compile.pair.json"))
            self.assertFalse(sdk.verify_strict_object(row, Path(row["object"]), self.ident, None))
            self.assertEqual(row["actionSha256"], sdk.action_digest(row))
        self.assertEqual(self.replay(self.items[:2], rows), 3)
        self.assertEqual(self.replay(self.items[1::-1], rows[::-1]), 3)
        self.assertFalse(self.valid(rows[::-1]))
        self.assertFalse(self.valid([rows[0]] * 2))
        with self.assertRaises(ValueError):
            self.replay(self.items[1:2], rows[1:])
        with self.assertRaises(ValueError):
            self.replay(self.items[:2] + self.items[1:2], rows + rows[1:])

    def test_copied_header(self):
        clone = self.shared.with_name("different.hpp")
        write(clone, self.shared.read_bytes())
        self.substitute = {self.items[0]["source"]: clone}
        rows = self.pair()
        self.assertEqual([row["rc"] for row in rows], [0, 0])
        self.assertFalse(any(row["accepted"] for row in rows))
        self.assertFalse(self.valid([dict(row, accepted=True) for row in rows]))

    def test_mixed_or_rehashed_rows(self):
        rows = self.pair()
        for i in range(2):
            for field, value in dict(accepted=False, strictPairSha256="0" * 64, elapsedNs=1, startedNs=2, rc=1,
                                     argv=rows[i]["argv"][:-1], strictPairRole=rows[1-i]["strictPairRole"],
                                     generation=2, producerSha256="changed", sdkSha256="other",
                                     sourceSha256=rows[1-i]["sourceSha256"], timedOut=True,
                                     cwd=str(self.root), object=rows[1-i]["object"]).items():
                changed = copy.deepcopy(rows)
                changed[i][field] = value
                changed[i]["actionSha256"] = sdk.action_digest(changed[i])
                with self.subTest(i=i, field=field):
                    self.assertFalse(self.valid(changed))
        self.assertTrue(self.valid(rows))

    def test_physical_changes(self):
        rows = self.pair()
        paths = [self.shared, Path(rows[0]["object"]).with_name("compile.pair.json")]
        for row in rows:
            paths.extend(Path(row[key]) for key in ("dependencyFacts", "safetyReport", "diagnosticFacts",
                                                    "object", "source", "stdout", "stderr"))
        for path in paths:
            raw = path.read_bytes()
            path.write_bytes(raw + b" ")
            with self.subTest(path=path):
                self.assertFalse(self.valid(rows))
            path.write_bytes(raw)
        self.assertTrue(self.valid(rows))
        Path(rows[1]["object"]).with_name("compile.stdout").write_bytes(b"one process")
        self.assertFalse(self.valid(rows))

    def test_resigned_sidecars(self):
        rows = self.pair()
        for i, fields in [(0, dict(parserUnitExternal="other_symbol")), (1, dict(parserUnitRole="caller")),
                          (1, dict(parserUnitFunctions=[dict(binding=1, name="forward_symbol")])),
                          (0, dict(parserUnitFunctions=[dict(binding=1, name="x"), dict(binding=1, name="y")]))]:
            altered = copy.deepcopy(rows)
            path = Path(rows[i]["safetyReport"])
            old = path.read_bytes()
            a, b = old.splitlines()
            path.write_bytes(a + b"\n" + json.dumps(dict(json.loads(b), **fields)).encode() + b"\n")
            altered[i]["safetySha256"] = sdk.sha256(path)
            side = Path(rows[0]["object"]).with_name("compile.pair.json")
            raw = side.read_bytes()
            side.write_bytes(sdk._record_bytes(sdk._pair_record(altered)))
            for row in altered:
                row["strictPairSha256"] = sdk.sha256(side)
                row["actionSha256"] = sdk.action_digest(row)
            with self.subTest(index=i, fields=fields):
                self.assertFalse(self.valid(altered))
            path.write_bytes(old)
            side.write_bytes(raw)

    def test_overlap(self):
        rows = self.pair()
        extra = sdk.compile_native_unit(self.root, self.base, self.out, self.items[2], identity=self.ident)
        self.assertEqual(self.replay(self.items, rows + [extra]), 4)
        safety = Path(extra["safetyReport"])
        policy, summary = sdk.strict_safety(safety)
        for name in ("forward_symbol", "parse_symbol"):
            safety.write_text(json.dumps(policy) + "\n" + json.dumps(dict(summary, export=name)) + "\n")
            extra["safetySha256"] = sdk.sha256(safety)
            extra["actionSha256"] = sdk.action_digest(extra)
            with self.assertRaises(ValueError):
                self.replay(self.items, rows + [extra])

    def test_split(self):
        rows = [sdk.compile_native_unit(self.root, self.base, self.out, item, identity=self.ident)
                for item in self.items[:2]]
        self.assertTrue(rows[1]["accepted"])
        self.assertFalse(rows[0]["accepted"])
        self.assertEqual(self.replay(self.items[1:2], rows[1:]), 2)
        rows[0]["accepted"] = True
        self.assertFalse(self.valid(rows))
        with self.assertRaises(ValueError):
            self.replay(self.items[:2], rows)

    def test_attempts(self):
        for item in self.items[:2]:
            item["flags"] = ["-DINVALID"]
            with self.assertRaises(ValueError):
                self.pair()
            item["flags"] = []
        self.skip = self.items[0]["source"]
        rows = self.pair()
        self.assertEqual(len(self.processes), 1)
        self.assertTrue(all(row["accepted"] is False and row["rc"] == 0 for row in rows))

    def test_refused_caller(self):
        self.skip = self.items[0]["source"]
        self.rc = 1
        rows = self.pair()
        self.assertTrue(all(row["accepted"] is False and row["rc"] == self.rc for row in rows))
        self.assertEqual(rows[1]["objectSha256"], sdk.sha256(rows[1]["object"]))
        self.assertNotIn("objectSha256", rows[0])
        self.assertFalse(self.valid(rows))

    def test_order_before_link(self):
        inventory = [self.items[i] for i in (1, 2, 0)]
        state = sdk.blank_generation(3)
        # Stop at linker entry. No mock image may discharge a generation.
        with patch.object(sdk, "link_native_units", return_value=dict(accepted=False, rc=1)) as link:
            error = sdk.run_generation(self.root, self.compiler, self.sysroot, self.out, inventory,
                                       state, lambda: None, stage="S40strict", jobs=2)
        self.assertEqual(error["phase"], "link")
        self.assertEqual(len(self.processes), 2)
        self.assertEqual((state["attempted"], state["accepted"], state["verifiedInputs"]), (3, 3, 4))
        link.assert_called_once()
        self.assertEqual([r["id"] for r in link.call_args.args[3]], [i["id"] for i in inventory])

    def test_schedule(self):
        self.rc = 1
        for n, (strict, indices, jobs) in enumerate(((True, [1, 2, 0], 2), (True, [0, 2, 1], 1),
                                                    (False, [0, 2, 1], 3), (True, [1, 2], 2), (True, [2, 0], 2))):
            directory = self.home / str(n)
            directory.mkdir()
            inventory = [self.items[x] for x in indices]
            state = sdk.blank_generation(len(indices))
            self.processes = []
            error = sdk.run_generation(self.root, self.compiler, self.sysroot, directory / "generation1", inventory,
                                       state, lambda: None, stage="S40strict" if strict else "S40", jobs=jobs)
            paired = strict and len(indices) == 3
            self.assertEqual(error["id"], inventory[0]["id"])
            self.assertEqual(len(self.processes), len(indices) - int(paired))
            self.assertEqual([row["id"] for row in state["actions"]], [item["id"] for item in inventory])
            self.assertEqual(state["attempted"], len(indices))
            self.assertEqual((state["accepted"], state["notAttempted"]), (0, 0))
            self.assertEqual(sum(any(arg.startswith("--strict-provider=") for arg in argv)
                                 for argv in self.processes), int(paired))


if __name__ == "__main__":
    unittest.main()
