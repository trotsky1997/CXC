#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Pure source-inventory and admission tests; not a compiler/selfhost run."""
import importlib.util
from pathlib import Path
import tempfile
root=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("bootstrap",root/"sdk/native_self_bootstrap.py")
b=importlib.util.module_from_spec(spec);spec.loader.exec_module(b)
with tempfile.TemporaryDirectory() as name:
    output=Path(name)
    # Actual formal Native Make closure, without invoking any compiler.
    inventory,record=b.inventory(root,output)
    assert record["accepted"] and len(inventory)>=3
    assert inventory[0]["relative"]=="dev/cxc.cpp" and inventory[1]["relative"]=="dev/cppgm.cpp"
    assert inventory[1]["flags"]==["-Dmain=cxc_native_main"]
    assert len({x["source"] for x in inventory})==len(inventory)
    assert all(Path(x["source"]).is_file() for x in inventory)
    assert any(x["id"]=="driver/host_environment" for x in inventory)
    assert all(x["sourceBytes"]==Path(x["source"]).stat().st_size for x in inventory)
    for ids in ([],["support/unicode/utf8"]*2,["../../dev/cxc"],["missing/real_source"]):
        try:b.build_inventory(root,ids)
        except (ValueError,FileNotFoundError):pass
        else:raise AssertionError(ids)
    initial=b.blank_generation(len(inventory))
    assert initial["notAttempted"]==len(inventory) and not initial["actions"] and initial["binary"] is None
    absent=output/"not-built.obj"
    assert not b.strict_object_accepted({"rc":1},None,None,None,None,absent)
    assert not b.strict_object_accepted({"rc":0},None,None,None,None,absent)
    assert not b.elf_file(absent)
print("S40 inventory/admission unit pass")

