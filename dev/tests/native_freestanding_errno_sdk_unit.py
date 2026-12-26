#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Unit contract for the explicit SDK component, not a runtime proof."""
import importlib.util
from pathlib import Path
r=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("native_installer",r/"sdk/install_native_minimal.py")
i=importlib.util.module_from_spec(spec);spec.loader.exec_module(i)
assert i.component_selection([])==["core"]
assert i.component_selection(["freestanding-errno"])==["core","freestanding-errno"]
assert len(i.ERRNO_HEADERS)==3 and len(set(x[1] for x in i.ERRNO_HEADERS))==3
for source,_ in i.ERRNO_HEADERS:
    t=(r/"sdk"/source).read_text()
    assert t and "#include_next" not in t
assert "#include <cx/cerrno.hpp>" in (r/"sdk/libstdcxx/cxlib/cerrno").read_text()
for v in (["freestanding-errno","system"],["freestanding-errno","freestanding-errno"],["freestanding"]):
    try:i.component_selection(v)
    except ValueError:pass
    else:raise AssertionError(v)
print("S40 selected freestanding errno SDK unit pass")
