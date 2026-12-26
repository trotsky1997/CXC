#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Pure selection closure using the actual installer implementation."""
import importlib.util
from pathlib import Path
import unittest
p=Path(__file__).resolve().parents[2]/"sdk/install_native_minimal.py"
spec=importlib.util.spec_from_file_location("native_sdk_install",p)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
class Selection(unittest.TestCase):
    def test_default_core(self): self.assertEqual(m.component_selection([]),["core"])
    def test_explicit_core(self): self.assertEqual(m.component_selection(["core"]),["core"])
    def test_module_closure(self): self.assertEqual(m.component_selection(["modules"]),["core","modules"])
    def test_unsupported(self):
        with self.assertRaises(ValueError): m.component_selection(["std"])
    def test_duplicates(self):
        with self.assertRaises(ValueError): m.component_selection(["modules","modules"])
    def test_ambiguous(self):
        with self.assertRaises(ValueError): m.component_selection(["core","modules"])
if __name__=="__main__": unittest.main()
