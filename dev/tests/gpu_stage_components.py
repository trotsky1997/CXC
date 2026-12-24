"""Fixed-input product CLI cases. This file is source only until explicitly run.

Usage after a caller builds the tool:
  python3 tests/gpu_stage_components.py --stage ./cxc-gpu-stage
  python3 tests/gpu_stage_components.py --stage ./cxc-gpu-stage-cuda --cuda
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ARGUMENTS = None


class StageComponents(unittest.TestCase):
    def invoke(self, stage, source, *options, ok=True):
        with tempfile.TemporaryDirectory(prefix="cxc-stage-input-") as directory:
            path = Path(directory) / "stage.txt"
            path.write_bytes(source.encode("utf-8") if isinstance(source, str) else source)
            completed = subprocess.run(
                [str(Path(ARGUMENTS.stage).resolve()), stage, *options, str(path)],
                capture_output=True, text=True, encoding="utf-8", timeout=30, check=False,
            )
        result = json.loads(completed.stdout)
        self.assertEqual(result["schema"], "cxc.gpu-stage.v1")
        self.assertEqual(result["ok"], ok, completed.stdout + completed.stderr)
        self.assertEqual(completed.returncode, 0 if ok else 1)
        return result

    def test_reachability_chain_and_disconnected_cycle(self):
        graph = "6 1 0\n0\n1 0\n1 1\n1 2\n1 5\n1 4\n"
        result = self.invoke("reachability", graph, "--device=cpu")
        self.assertEqual(result["reachable"], [1, 1, 1, 1, 0, 0])
        self.assertEqual(result["rounds"], 4)
        self.assertEqual(result["device"], "cpu")

    def test_convergence_limit_is_a_failure(self):
        result = self.invoke("reachability", "3 1 0 0 1 0 1 1", "--device=cpu", "--max-rounds=2", ok=False)
        self.assertIn("did not converge", result["error"])

    def test_relocation_sorted_and_based_on_section_address(self):
        source = "16 0x1000 3\npc32 0x1010 -4 12\nabs64 0x1122334455667788 0 0\npc32 0x1000 -4 8\n"
        result = self.invoke("relocate", source, "--compile-device=cpu")
        self.assertEqual(result["patches"], [
            {"input": 1, "offset": 0, "size": 8, "bytes": "8877665544332211"},
            {"input": 2, "offset": 8, "size": 4, "bytes": "f4ffffff"},
            {"input": 0, "offset": 12, "size": 4, "bytes": "00000000"},
        ])

    def test_relocation_overflow_and_overlap_are_reported(self):
        overflow = self.invoke("relocate", "8 0 1 abs64 0xffffffffffffffff 1 0", "--device=cpu", ok=False)
        self.assertIn("relocation 0", overflow["error"])
        self.assertIn("overflows", overflow["error"])
        overlap = self.invoke("relocate", "12 0 2 abs64 1 0 0 pc32 1 0 4", "--device=cpu", ok=False)
        self.assertIn("overlaps", overlap["error"])

    def test_use_def_multiple_operands_and_missing_definition(self):
        graph = "10 4\n0 0\n2 2 0 2\nnone 2 7 2\n4 2 4 9\n"
        result = self.invoke("use-def", graph, "--device=auto")
        self.assertEqual([use["definition"] for use in result["uses"]], [0, 1, None, 1, 3, None])
        self.assertEqual([use["instruction"] for use in result["uses"]], [1, 1, 2, 2, 3, 3])
        self.assertEqual(result["useOffsets"], [0, 1, 3, 3, 4])
        self.assertEqual(result["useIndices"], [0, 1, 3, 4])
        duplicate = self.invoke("use-def", "1 2 0 0 0 0", "--device=cpu", ok=False)
        self.assertIn("more than one definition", duplicate["error"])

    def test_bracket_groups_preserve_offsets_and_recover_mismatch(self):
        source = "4\n4 ( 10 [ 11 ] 12 ) 13\n3 ( 30 ] 31 } 32\n0\n1 { 100\n"
        result = self.invoke("brackets", source, "--device=auto")
        self.assertEqual(result["matches"], [3, 2, 1, 0, None, None, None, None])
        self.assertEqual(result["issues"], [
            {"token": 5, "group": 1, "offset": 31, "kind": "mismatched-close"},
            {"token": 6, "group": 1, "offset": 32, "kind": "unmatched-close"},
            {"token": 7, "group": 3, "offset": 100, "kind": "unmatched-open"},
        ])

    def test_lowered_integer_queries(self):
        result = self.invoke("representable", "5 i8 127 i8 128 i8 -128 u64 18446744073709551615 u8 -0", "--device=auto")
        self.assertEqual(result["representable"], [True, False, True, True, True])
        equality = self.invoke("type-equality", "2 i32 i32 i32 u32", "--device=cpu")
        self.assertEqual(equality["equal"], [True, False])
        conversion = self.invoke("integer-conversion", "3 i16 u8 i8 u16 i32 u32", "--device=cpu")
        self.assertEqual(conversion["types"], ["i16", "u16", "u32"])

    def test_resident_transfer_keeps_arbitrary_bytes(self):
        result = self.invoke("resident", b"\x00\xffA\r\n", "--device=auto")
        self.assertEqual(result["bytes"], "00ff410d0a")
        self.assertEqual(result["byteSize"], 5)

    def test_input_error_has_file_and_offset(self):
        result = self.invoke("reachability", "2 1 0 0 1 -1", "--device=cpu", ok=False)
        self.assertIn("input byte", result["error"])
        self.assertTrue(result["input"].endswith("stage.txt"))
        trailing = self.invoke("relocate", "0 0 0 extra", "--device=cpu", ok=False)
        self.assertIn("trailing", trailing["error"])

    def test_explicit_gpu_never_claims_cpu_execution(self):
        result = self.invoke("relocate", "8 0 1 abs64 42 0 0", "--device=gpu", ok=ARGUMENTS.cuda)
        if ARGUMENTS.cuda:
            self.assertEqual(result["device"], "gpu")
            self.assertEqual(result["patches"][0]["bytes"], "2a00000000000000")
        else:
            self.assertIn("GPU backend unavailable", result["error"])
        self.assertEqual(result["requested"], "gpu")

    def test_stage_capability_scope_is_explicit(self):
        completed = subprocess.run([str(Path(ARGUMENTS.stage).resolve()), "--capabilities"],
                                   capture_output=True, text=True, encoding="utf-8", timeout=30, check=False)
        self.assertEqual(completed.returncode, 0)
        report = json.loads(completed.stdout)
        self.assertIn("reachability", report["cliStages"])
        self.assertIn("relocation", report["cliStages"])
        self.assertEqual(report["cudaBuilt"], ARGUMENTS.cuda)
        self.assertEqual(report["integerModel"], "lowered-width-without-cpp-promotions")
        self.assertFalse(report["sharedResidentPipeline"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", required=True)
    parser.add_argument("--cuda", action="store_true", help="Require a CUDA tool and available device")
    ARGUMENTS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
