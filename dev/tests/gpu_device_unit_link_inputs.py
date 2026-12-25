#!/usr/bin/env python3
"""Check device-unit's actual Make compile/link recipe without allocating a GPU."""
from pathlib import Path
import subprocess
import unittest


class DeviceUnitLink(unittest.TestCase):
    def test_uses_lowir_model_and_omits_stage_main(self):
        dev = Path(__file__).resolve().parents[1]
        result = subprocess.run(
            ["make", "-n", "cxc-gpu-device-unit-build", "GPU_NVCC=/usr/bin/nvcc",
             "CXX=g++", "CPPGM_HOST_CXX=g++"], cwd=dev, text=True,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True,
        )
        commands = [line for line in result.stdout.splitlines()
                    if ' -o ' in line and 'device-unit ' in line and 'device_unit.cpp' in line]
        self.assertEqual(len(commands), 1, result.stdout[-3000:])
        link = commands[0]
        for obj in ("lowir/program.o", "lowir/literals.o", "lowir/text_reader.o"):
            self.assertIn(obj, link)
        self.assertNotIn("gpu_compile/stage_main.o", link)


if __name__ == "__main__":
    unittest.main()
