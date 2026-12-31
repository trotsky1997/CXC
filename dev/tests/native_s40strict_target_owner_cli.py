#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Ordinary Native C++29 baseline for the two real target parser owners."""

import argparse
from pathlib import Path

from native_s40_check import NativeCheck, ROOT, require
from native_s40_current_posttoken_weak_exact_roles import Elf

PARSE = "_ZN6target5parseERKSsRN12target_model6TargetE"
FORWARD = "_ZN6native12parse_targetERKSsRN12target_model6TargetE"


def imports(elf):
    return [s for s in elf.syms if s["symbol"] and not s["sectionIndex"]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    args = parser.parse_args()
    check = NativeCheck(args.cxc, args.directory, edition=29)
    check.base.extend(("-nostdinc", "-nostdinc++"))
    src = ROOT / "dev/src"
    headers = [src / path for path in ("target/target.h", "target_model.h",
                                        "target_model_records.h", "target_model_target.h")]
    provider = check.compile_source(src / "target/target.cpp", "provider", headers)
    headers.append(src / "native/target.h")
    consumer = check.compile_source(src / "native/target.cpp", "forwarder", headers)
    driver = check.compile_source(ROOT / "dev/tests/fixtures/native_entry_consumers/target_matrix.cpp",
                                  "matrix", headers)
    # The provider only borrows counted bytes and literals. A hidden allocation
    # or dependency on an external C-string implementation must be visible.
    impl = Elf(provider.read_bytes())
    impl.function(PARSE, 1)
    require(not imports(impl), f"unexpected parser imports {imports(impl)}")
    wrapper = Elf(consumer.read_bytes())
    fn = wrapper.function(FORWARD, 1)
    refs = imports(wrapper)
    require(len(refs) == 1 and refs[0]["symbol"] == PARSE and refs[0]["binding"] == 1
            and refs[0]["type"] == 2, f"unexpected forwarding imports {refs}")
    calls = fn["relocations"]
    require(len(calls) == 1 and calls[0]["target"] == PARSE and calls[0]["type"] == 4
            and calls[0]["addend"] == -4, f"unexpected provider call {calls}")
    check.link_and_run("targets", [driver, consumer, provider])


if __name__ == "__main__":
    main()
