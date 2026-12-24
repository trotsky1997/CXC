#!/usr/bin/env python3
"""Unit source for execution-device planning and the CPU-only stage component.

The compiler invocations are --print-plan only. The stage cases classify a
fixed local text file; they never compile a target program or invoke CUDA tools.
"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CXC = None
STAGE = None


class DeviceCli(unittest.TestCase):
    def setUp(self):
        self.arena = tempfile.TemporaryDirectory(prefix="cxc_device_unit_")
        self.addCleanup(self.arena.cleanup)
        self.root = Path(self.arena.name)
        self.source = self.root / "source.cpp"
        self.source.write_text("name123 42\n", encoding="utf-8")

    def call(self, program, *arguments):
        result = subprocess.run([str(program), *map(str, arguments)], cwd=self.root,
                                text=True, encoding="utf-8", capture_output=True, timeout=30)
        try:
            report = json.loads(result.stdout)
        except json.JSONDecodeError:
            self.fail("device entry did not return one JSON report: " + result.stdout + result.stderr)
        return result, report

    def plan(self, device):
        return self.call(CXC, "--backend=native", "--compile-device=" + device,
                         "--target=aarch64-linux", "--print-plan", "--json", self.source, "-c")

    def test_cpu_gpu_and_auto_are_native_stage_options(self):
        for device in ("cpu", "gpu", "auto"):
            with self.subTest(device=device):
                result, plan = self.plan(device)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertEqual(plan["compileDeviceRequested"], device)
                self.assertIn("--compile-device=" + device, plan["argv"])
                self.assertIn("--target=aarch64-linux", plan["argv"])
                self.assertEqual(plan["compileDeviceStages"], [] if device == "cpu" else ["byte-classification", "native-leaf-object", "native-link-archives", "native-link-symbols", "native-link-relocations"])

    def test_default_cpu_plan_does_not_add_a_device_stage(self):
        result, plan = self.call(CXC, "--backend=native", "--print-plan", "--json", self.source, "-c")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(plan["compileDeviceRequested"], "cpu")
        self.assertEqual(plan["compileDevicePath"], "native-cpu")
        self.assertFalse(any(item.startswith("--compile-device=") for item in plan["argv"]))

    def test_compile_device_report_preserves_actual_observation_status(self):
        self.source.write_text("int main() { return 0; }\n", encoding="utf-8")
        result, report = self.call(CXC, "--backend=native", "--compile-device=auto", "--json", "-fsyntax-only", self.source)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(report["compileDeviceRequested"], "auto")
        observation = report["compileDeviceReport"]
        self.assertIn(observation["observationStatus"], ("observed", "unreported"))
        self.assertIsInstance(observation["observations"], list)

    def test_normal_compilation_emits_source_lowir_facts(self):
        self.source.write_text("int main() { int x = 4; return x; }\n", encoding="utf-8")
        material = self.root / "facts.json"
        result = subprocess.run(
            [str(CXC), "--backend=native", "--compile-device=cpu", "-fsyntax-only",
             "--emit-compile-facts=" + str(material), str(self.source)],
            cwd=self.root, text=True, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        report = json.loads(material.read_text(encoding="utf-8"))
        self.assertEqual(report["factsSchema"], "cxc.lowir-facts.v1")
        self.assertEqual(report["requested"], "cpu")
        self.assertEqual(report["input"], str(self.source))
        self.assertFalse(report["optimizationChanged"])
        function = next(row for row in report["functions"] if row["name"] == "main")
        self.assertIn("localInitialization", function)
        self.assertIn("pointerOrigins", function)
        self.assertGreaterEqual(function["location"]["line"], 1)
        self.assertFalse((self.root / "source.o").exists())

    def test_compile_facts_with_native_object(self):
        self.source.write_text("int main() { return 7; }\n", encoding="utf-8")
        material = self.root / "facts.json"
        target = self.root / "compiled.o"
        result = subprocess.run(
            [str(CXC), "--backend=native", "--compile-device=auto", "-c",
             "--emit-compile-facts=" + str(material), str(self.source), "-o", str(target)],
            cwd=self.root, text=True, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(json.loads(material.read_text(encoding="utf-8"))["requested"], "auto")
        self.assertTrue(target.is_file())

    def test_invalid_device_is_a_driver_error(self):
        result, error = self.plan("unknown")
        self.assertEqual(result.returncode, 2, result.stdout + result.stderr)
        self.assertIn("cpu, gpu or auto", error["error"])

    def test_cpu_stage_consumes_input_and_reports_actual_device(self):
        result, report = self.call(STAGE, "classify", "--compile-device=cpu", "--tokens", self.source)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(report["schema"], "cxc.gpu-stage.v1")
        self.assertTrue(report["ok"])
        self.assertEqual(report["requested"], "cpu")
        self.assertEqual(report["device"], "cpu")
        self.assertEqual(report["counts"]["identifier"], 4)
        self.assertEqual(report["counts"]["digit"], 5)
        self.assertEqual(report["tokens"][0], {"offset": 0, "class": "identifier"})

    def test_auto_cpu_fallback_is_reported_by_cpu_only_component(self):
        result, capabilities = self.call(STAGE, "--capabilities")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue(capabilities["cpu"])
        self.assertTrue(capabilities["targetIsaIndependent"])
        if capabilities["cudaBuilt"]:
            self.skipTest("the fallback case selects the separately built CPU-only component")
        result, report = self.call(STAGE, "classify", "--device", "auto", self.source)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(report["device"], "cpu")
        result, error = self.call(STAGE, "classify", "--device", "gpu", self.source)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(error["ok"])
        self.assertIn("GPU backend unavailable", error["error"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--stage", required=True, type=Path)
    options, remaining = parser.parse_known_args()
    CXC = options.cxc.absolute()
    STAGE = options.stage.absolute()
    unittest.main(argv=[sys.argv[0], *remaining])
