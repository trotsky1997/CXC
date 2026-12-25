"""Check only the native local-stack-epoch policy; never execute the input."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path
import unittest


class StrictDriver(unittest.TestCase):
    def test_empty_report_path_still_rejected_by_toolchain(self):
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "main.cpp"
            source.write_text("int main() { return 0; }\n", encoding="utf-8")
            run = subprocess.run([str(CXC), "--backend=native", "-fsyntax-only",
                                  "--emit-compile-facts=", str(source)], cwd=work,
                                 capture_output=True, text=True, timeout=30)
            self.assertNotEqual(run.returncode, 0)
            self.assertIn("--emit-compile-facts requires one explicit output file", run.stderr)

    def test_empty_and_unsupported_in_same_translation_unit(self):
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "policy.cpp"
            facts = Path(work) / "facts.json"
            source.write_text("int literal() { return 7; }\n"
                              "int value = 5; int read_value() { int* p = &value; return *p; }\n", encoding="utf-8")
            run = subprocess.run([str(CXC), "--backend=native", "--compile-device=cpu",
                                  "-fsyntax-only", "--emit-compile-facts=" + str(facts),
                                  str(source)], cwd=work, capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stderr + run.stdout)
            report = json.loads(facts.read_text(encoding="utf-8"))
            self.assertEqual(report["factsSchema"], "cxc.lowir-facts.v1")
            functions = {row["name"]: row for row in report["functions"]}
            clean, indirect = functions["literal"], functions["read_value"]
            for function in (clean, indirect):
                self.assertEqual(function["nativeStrictLifetime"]["scope"], "local-stack-epoch")
                self.assertEqual(function["stackLifetime"]["status"], "computed")
            self.assertEqual(clean["pointerOrigins"]["status"], "empty")
            self.assertFalse(clean["pointerOrigins"]["completed"])
            self.assertEqual(clean["pointerOrigins"]["rows"], [])
            self.assertEqual(clean["nativeStrictLifetime"]["status"], "covered-no-findings")
            self.assertEqual(clean["nativeStrictLifetime"]["findings"], [])
            self.assertEqual(indirect["pointerOrigins"]["status"], "computed")
            self.assertTrue(indirect["pointerOrigins"]["completed"])
            policy = indirect["nativeStrictLifetime"]
            self.assertEqual(policy["status"], "unsupported")
            self.assertEqual(policy["provenViolationCount"], 0)
            self.assertIn(("unsupported", "lowir.stack_lifetime.unsupported_unknown_or_derived_address"),
                          [(row["kind"], row["code"]) for row in policy["findings"]])


    def test_initialization_diagnostic_and_unknown_epoch_scope(self):
        # Compile facts, never run potentially undefined source.
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "scope.cpp"
            facts = Path(work) / "scope.json"
            source.write_text("int clean() { int value = 7; return value; }\n"
                              "int missing() { int value; return value; }\n"
                              "int global = 5; int indirect() { int* p = &global; return *p; }\n",
                              encoding="utf-8")
            run = subprocess.run([str(CXC), "--backend=native", "--compile-device=cpu",
                                  "-fsyntax-only", "--emit-compile-facts=" + str(facts),
                                  str(source)], cwd=work, capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stderr + run.stdout)
            report = json.loads(facts.read_text(encoding="utf-8"))
            functions = {row["name"]: row for row in report["functions"]}
            positive = functions["clean"]["localInitialization"]
            self.assertEqual(positive["status"], "computed")
            self.assertEqual(positive["diagnostics"], [])
            violation = functions["missing"]["localInitialization"]
            self.assertEqual(violation["status"], "computed")
            self.assertTrue(violation["advisory"])
            self.assertTrue(any(row.get("slotName") == "value" and row.get("line") == 2
                                for row in violation["diagnostics"]), violation)
            unknown = functions["indirect"]["nativeStrictLifetime"]
            self.assertEqual(unknown["scope"], "local-stack-epoch")
            self.assertEqual(unknown["status"], "unsupported")
            self.assertEqual(unknown["provenViolationCount"], 0)
            self.assertIn("lowir.stack_lifetime.unsupported_unknown_or_derived_address",
                          [row["code"] for row in unknown["findings"]])


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxc", type=Path, required=True)
    CXC = parser.parse_args().cxc.resolve()
    unittest.main(argv=[__file__])
