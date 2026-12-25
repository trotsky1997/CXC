"""Exercise the resident-session stage with an explicitly supplied executable."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class ResidentSessionCLI(unittest.TestCase):
    executable = None

    def invoke(self, script, stage="resident-session"):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "session.txt"
            path.write_text(script, encoding="utf-8")
            result = subprocess.run(
                [self.executable, stage, "--device", "cpu", str(path)],
                capture_output=True, text=True, check=False)
        return result.returncode, json.loads(result.stdout)

    def test_write_classify_read_release(self):
        status, doc = self.invoke(
            "budget 4\nput 1 1 613b\ninfo 1\nclassify 1 1\n"
            "read 1 1 0 2\nclose\n")
        self.assertEqual(status, 0)
        self.assertTrue(doc["ok"])
        ops = doc["operations"]
        self.assertEqual(ops[1]["generation"], 1)
        self.assertEqual(ops[1]["size"], 2)
        self.assertEqual(ops[2]["execution"], "cpu")
        self.assertEqual(ops[2]["byteCount"], 2)
        self.assertEqual(ops[3]["bytes"], "613b")
        self.assertEqual(doc["retainedBytes"], 0)

    def test_old_generation_and_cancel(self):
        status, doc = self.invoke(
            "budget 4\nput 7 1 61\nput 7 2 62\nread 7 1 0 1\n"
            "cancel\nclassify 7 2\nclear-cancel\nread 7 2 0 1\ndrop 7\n")
        self.assertNotEqual(status, 0)
        self.assertFalse(doc["ok"])
        ops = doc["operations"]
        self.assertFalse(ops[2]["ok"])
        self.assertFalse(ops[4]["ok"])
        self.assertEqual(ops[6]["bytes"], "62")
        self.assertEqual(doc["retainedBytes"], 0)

    def test_derived_dependency_material(self):
        status, doc = self.invoke(
            "64 9\n"
            "put 1 1 0 2 97 98\nclean 1 1\n"
            "put 2 1 0 1 59\nclean 2 1\n"
            "derive-byte-classes 3 1 2 1 1 2 1\n"
            "read 3 1 0 3\nput 1 2 0 2 99 100\n"
            "dirty\nderive-byte-classes 3 2 2 1 2 2 1\n",
            stage="resident-dependencies")
        self.assertEqual(status, 0)
        ops = doc["operations"]
        self.assertTrue(ops[4]["ok"])
        self.assertEqual(ops[4]["resultBytes"], 3)
        self.assertEqual(len(ops[5]["bytes"]), 6)
        self.assertIn(3, ops[7]["dirty"])
        self.assertFalse(ops[8]["ok"])

    def test_batch_statuses_and_input_transfer_provenance(self):
        status, doc = self.invoke(
            "budget 8\nput 7 1 6162\nput 7 2 3362\n"
            "classify-batch 7 2 7 1 9 1\ncancel\nclassify-batch 7 2\n"
            "clear-cancel\ndrop 7\nclose\n")
        self.assertNotEqual(status, 0)
        operations = doc["operations"]
        rows = operations[2]["items"]
        self.assertEqual([r["status"] for r in rows], ["classified","stale-generation","missing-material"])
        self.assertEqual((rows[0]["execution"],rows[0]["allocation"],rows[0]["byteCount"]), ("cpu","cpu",2))
        self.assertIs(rows[0]["hostCopyPerformed"], True)
        self.assertEqual(operations[4]["items"][0]["status"], "cancelled")
        self.assertEqual(doc["retainedBytes"], 0)

    def test_missing_budget(self):
        status, doc = self.invoke("put 1 2 61\n")
        self.assertNotEqual(status, 0)
        self.assertFalse(doc["ok"])


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("usage: gpu_stage_resident_cli.py STAGE_EXECUTABLE")
    ResidentSessionCLI.executable = sys.argv[1]
    unittest.main(argv=[sys.argv[0]])
