"""Actual cxc-gpu-stage LowIR reader/facts entry; unit source only until run."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import unittest

STAGE = None
CUDA = False
FIXTURES = Path(__file__).parent / "fixtures/gpu-facts"

class LowirFactsCli(unittest.TestCase):
    def call(self, device="cpu", name="functions.lowir", extra=()):
        result = subprocess.run([str(STAGE), "lowir-facts", "--device=" + device, *extra, str(FIXTURES / name)],
                                capture_output=True, text=True, encoding="utf-8", timeout=30, check=False)
        return result, json.loads(result.stdout)

    def test_normal_reader_exports_each_function_and_original_ids(self):
        result, facts = self.call()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue(facts["ok"] and facts["complete"])
        self.assertFalse(facts["optimizationChanged"])
        self.assertEqual(facts["loweringDevice"], "cpu")
        self.assertEqual([f["name"] for f in facts["functions"]], ["literal", "paths"])
        self.assertEqual(len({f["symbol"] for f in facts["functions"]}), 2)
        paths = facts["functions"][1]
        self.assertEqual(paths["cfg"]["reachable"], [1, 1, 1, 0])
        self.assertEqual(paths["useDef"]["parameterIds"], [0])
        self.assertEqual(paths["useDef"]["uses"][0]["definitionKind"], "parameter")

    def test_literal_invalid_status_and_neutral_i64_survive_export(self):
        result, facts = self.call()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        values = facts["functions"][0]["literalFolds"]["values"]
        self.assertEqual([value["value"] for value in values], [42, None, 42])
        self.assertEqual(values[1]["status"], "invalid")
        rows = facts["functions"][0]["types"]["rows"]
        self.assertTrue(any(row["kind"] == "i64" and row["integerQuery"]["signedness"] == "neutral" for row in rows))
        self.assertTrue(facts["functions"][0]["types"]["cpuOnly"])

    def test_automatic_selection_reports_cpu_fallback(self):
        result, facts = self.call("auto")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        if not CUDA:
            for function in facts["functions"]:
                for stage in ("cfg", "useDef"):
                    self.assertEqual(function[stage]["device"], "cpu")
                    self.assertTrue(function[stage]["fallback"])

    def test_explicit_gpu_does_not_claim_a_cpu_compute(self):
        result, facts = self.call("gpu")
        self.assertEqual(result.returncode, 0 if CUDA else 1, result.stdout + result.stderr)
        self.assertEqual(facts["ok"], CUDA)
        if CUDA:
            self.assertEqual(facts["functions"][0]["cfg"]["device"], "gpu")
        else:
            self.assertEqual(facts["functions"][0]["cfg"]["status"], "error")
            self.assertTrue(facts["functions"][0]["cfg"]["attempted"])
            self.assertIsNone(facts["functions"][0]["cfg"]["device"])

    def test_maximum_rounds_reaches_actual_cfg_stage(self):
        result, facts = self.call(extra=("--max-rounds=1",))
        self.assertEqual(result.returncode, 1)
        self.assertFalse(facts["ok"])
        self.assertIn("did not converge", facts["functions"][1]["cfg"]["message"])

    def test_existing_reader_errors_keep_the_file_location(self):
        result, facts = self.call(name="invalid.lowir")
        self.assertEqual(result.returncode, 1)
        self.assertFalse(facts["ok"])
        self.assertIn("invalid.lowir", facts["error"])

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--cuda", action="store_true")
    args, remaining = parser.parse_known_args()
    STAGE, CUDA = args.stage.resolve(), args.cuda
    unittest.main(argv=[sys.argv[0], *remaining])
