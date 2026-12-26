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
    def test_core_header_closure(self): self.assertEqual(m.component_selection(["core-headers"]),["core","core-headers"])
    def test_core_module_closure(self): self.assertEqual(m.component_selection(["core-module"]),["core","core-headers","core-module"])
    def test_exact_public_header_inventory(self):
        self.assertEqual(len(m.CORE_HEADERS),25)
        self.assertEqual(len(m.CORE_HEADERS),len(set(m.CORE_HEADERS)))
        self.assertIn("cx/core.hpp",m.CORE_HEADERS)
        self.assertIn("cx/core/strict.hpp",m.CORE_HEADERS)
        self.assertIn("cx/core/core_scalar_api.hpp",m.CORE_HEADERS)
    def test_unrequested_combination(self):
        with self.assertRaises(ValueError): m.component_selection(["modules","core-module"])
    def test_system_closure(self): self.assertEqual(m.component_selection(["system"]),["core","system"])
    def test_system_combination(self):
        with self.assertRaises(ValueError): m.component_selection(["system","core-headers"])
    def test_network_closure(self): self.assertEqual(m.component_selection(["network"]),["core","network"])
    def test_network_combination(self):
        with self.assertRaises(ValueError): m.component_selection(["system","network"])
    def test_unsupported(self):
        with self.assertRaises(ValueError): m.component_selection(["std"])
    def test_duplicates(self):
        with self.assertRaises(ValueError): m.component_selection(["modules","modules"])
    def test_ambiguous(self):
        with self.assertRaises(ValueError): m.component_selection(["core","modules"])
if __name__=="__main__": unittest.main()
