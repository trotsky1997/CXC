#!/usr/bin/env python3
"""Actual Make source-list regression for the CPU native CXC link."""
from collections import Counter
from pathlib import Path
import subprocess
import unittest


class NativeEngineSourceSet(unittest.TestCase):
    def test_lexical_analysis_overlap_links_once(self):
        dev = Path(__file__).resolve().parents[1]
        recipe = """include frontend_source_sets.mk
native:
	@printf '%s\\n' $(CXC_NATIVE_SOURCE_IDS)
analysis:
	@printf '%s\\n' $(CXC_NATIVE_ANALYSIS_IDS)
"""
        def words(target):
            result = subprocess.run(["make", "--no-print-directory", "-s", "-f", "-", target],
                                    cwd=dev, input=recipe, text=True,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
            return result.stdout.split()
        native = Counter(words("native"))
        analysis = Counter(words("analysis"))
        for name in ("horizontal_whitespace_runs", "physical_decimal_runs",
                     "simple_quoted_runs", "line_splice_columns"):
            source = "gpu_compile/" + name
            self.assertEqual(native[source], 1, source)
            self.assertEqual(analysis[source], 1, "CUDA analysis replacement must remain available")
        self.assertEqual([name for name, count in native.items() if count != 1], [])


if __name__ == "__main__":
    unittest.main()
