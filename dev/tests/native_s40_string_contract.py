# SPDX-License-Identifier: Apache-2.0
"""Cross-check selected string consumers against the installed SDK manifest and archives."""
import json
from pathlib import Path

COMPONENTS = [
    "core", "freestanding-errno", "freestanding-stdio", "freestanding-headers",
    "freestanding-cstdlib", "freestanding-output", "freestanding-string",
    "freestanding-functional", "freestanding-vector", "freestanding-platform",
    "freestanding-process", "freestanding-memory", "freestanding-stdexcept",
    "freestanding-worker", "freestanding-system-error", "freestanding-fs-paths",
]


def string_inputs(sdk, selected):
    manifest = json.loads((sdk / "share/cxc/sdk.json").read_bytes())
    assert manifest["schema"] == "cxc.sdk.v1" and manifest["profile"] == "native-freestanding-runtime"
    assert manifest["sysroot"] == "sysroot" and manifest["triple"] == "x86_64-pc-linux-gnu"
    assert selected["selectedComponents"] == COMPONENTS, selected["selectedComponents"]
    root = sdk / "sysroot/usr/lib/cxc/freestanding-string/include"
    listed = {sdk / name for name, meta in manifest["files"].items() if meta["kind"] == "native-string-header"}
    present = {path for path in root.rglob("*") if path.is_file()}
    assert listed == present, ("SDK string header mismatch", listed - present, present - listed)
    assert all(path.resolve(strict=True) == path for path in listed)
    report = selected["components"]["freestanding-string"]
    assert report["kind"] == "native-freestanding-char-string-headers" and report["available"]
    assert report["scope"] == "native-owned-char-string-v1" and "archive" not in report
    assert report["includePath"] == str(root)
    work = selected["work"]
    assert report["headerFiles"] == work["stringHeaderFiles"] == len(listed), (
        "SDK string header count mismatch", report["headerFiles"], work["stringHeaderFiles"], len(listed))
    size = sum(path.stat().st_size for path in listed)
    assert report["headerExtentBytes"] == size and work["stringHeaderBytes"] == 0, (
        "SDK string header extent mismatch", report, size)
    # The entire component includes streams and conversion facilities.
    # A <string> consumer must traverse the owning implementation itself.
    required = {root / name for name in (
        "string", "cx/string.hpp", "cx/native_char_string.hpp", "cx/owned_char_storage.hpp",
        "cx/decimal_representation.hpp", "cx/decimal_digits_core.hpp",
        "cx/native_decimal_tail.hpp", "cx/base64_bytes_core.hpp", "cx/native_code_unit_string.hpp")}
    assert required <= listed, ("missing selected string inputs", required - listed)
    traits = "sysroot/usr/lib/cxc/freestanding-headers/include/cx/char_traits_core.hpp"
    assert manifest["files"][traits]["kind"] == "native-freestanding-header"
    return required | {sdk / traits}


def selected_archives(selected, proof):
    work = selected["work"]
    for key, name in (("Cstdlib", "cstdlib"), ("Output", "output")):
        component = selected["components"]["freestanding-" + name]
        decoded = proof["sdk" + key + "MembersDecoded"]
        used = proof["sdk" + key + "MembersSelected"]
        assert component["archiveMembers"] == work[name + "ArchiveMembers"] == decoded, (
            name, component["archiveMembers"], work[name + "ArchiveMembers"], decoded)
        assert 0 < used <= decoded, (name, used, decoded)
        assert Path(component["archive"]).stat().st_size == component["archiveBytes"]
    assert proof["sdkOutputMembersSelected"] == 1
    assert proof["sdkRuntimeMembersDecoded"] == work["archiveMembers"]
    assert proof["sdkRuntimeMembersSelected"] == 2
