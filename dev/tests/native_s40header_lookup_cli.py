#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise ordinary candidate order and exact SDK paths across fresh Native actions."""
import argparse
import hashlib
import json
import os
from pathlib import Path

from native_s40_check import NativeCheck, require


def put(path, code):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(code)
    return path


def setup(d, sysroot):
    stdint = sysroot / "usr/include/stdint.h"
    archive = sysroot / "usr/lib/libcxrt-minimal.a"
    require(stdint.is_file() and archive.is_file(), "expected a selected Linux Native SDK")
    shadow = d / "first/choice.hpp"
    shadow.parent.mkdir()
    fallback = put(d / "second/choice.hpp", "constexpr int choice = 10;\n")
    real = put(d / "physical/member.hpp", "constexpr int member = 20;\n")
    (real.parent / "child").mkdir()
    (d / "alias-dir").symlink_to("physical/child", target_is_directory=True)
    put(d / "member.hpp", "#error resolved symlink/.. lexically\n")
    once = put(d / "once.hpp", "#pragma once\nconstexpr int common = 3;\n")
    alias = d / "alias.hpp"
    os.link(once, alias)
    body = put(d / "part.inc", "constexpr int FIELD = N;\n")
    # Both an actual archive and a noncanonical spelling of an actual
    # selected header are physically present. Neither is an SDK lookup hit.
    blocked = [str(archive), f"{stdint.parent}/./stdint.h", f"{stdint.parent}//float.h",
               f"{sysroot.parent}/./{sysroot.name}/usr/include/stdint.h"]
    denied = "".join(f'#if __has_include("{name}")\n#error invalid SDK hit\n#endif\n' for name in blocked)
    source = put(d / "case.cpp", denied + f"""#if !__has_include("{stdint}")
#error lost pinned SDK header
#endif
#include <stdint.h>
#include "alias-dir/../member.hpp"
#include "once.hpp"
#include "alias.hpp"
#if !__has_include(<choice.hpp>)
#error missing fallback
#endif
#include <choice.hpp>
#define FIELD x
#define N 4
#include "part.inc"
#undef FIELD
#undef N
#define FIELD y
#define N 5
#include "part.inc"
int main() {{ return choice + member + common + x + y; }}
""")
    return source, shadow, fallback, [real, once, alias, body], blocked


def inspect(report, deps, source, shadow, fallback, blocked):
    rows = report["events"]
    require(report["schema"] == "cxc.native-include-trace.v1"
            and report["scope"] == "ordinary-preprocessor" and report["reusable"] is False
            and report["accepted"] is report["complete"] is True and report["truncated"] is False
            and report["source"] == deps["source"] == str(source) and report["unitCount"] == 1
            and report["eventCount"] == len(rows) and rows[-1]["event"] == "end"
            and rows[-1]["probes"] == deps["probeAttempts"] == sum(e["event"] == "candidate" for e in rows),
            "trace is incomplete or lost attempts")
    group, runs = [], {}
    for event in rows:
        if event["event"] == "request":
            require(not group, "nested unclosed request")
            group = [event]
        elif event["event"] == "candidate":
            group.append(event)
        elif event["event"] == "result":
            q, *choices = group
            runs.setdefault(q["name"], []).append((q, choices, event))
            group = []
    require(not group, "missing result")
    for name in blocked:
        (request, candidates, result), = runs[name]
        require(request["op"] == "has-include" and result["status"] == "absent" and len(candidates) == 1
                and candidates[0]["path"] == name and candidates[0]["status"] == "failed", name)
    real = source.parent / "physical/member.hpp"
    link = runs["alias-dir/../member.hpp"][0][-1]
    require(link["path"].endswith("/alias-dir/../member.hpp") and link["inode"] == real.stat().st_ino,
            "symlink followed by parent selected a decoy")
    alias = runs["alias.hpp"][0][-1]
    require(alias["status"] == "once" and alias["path"] != alias["firstPath"] == str(source.parent/"once.hpp"),
            alias)
    require([e["status"] for _, _, e in runs["part.inc"]] == ["entered", "entered"], "lost second expansion")
    selected = shadow if shadow.exists() else fallback
    stat = selected.stat()
    expected = [str(shadow)] if selected == shadow else [str(shadow), str(fallback)]
    probes = runs["choice.hpp"]
    require([r["status"] for _, _, r in probes] == ["present", "entered"], probes)
    for i, (_, candidates, result) in enumerate(probes):
        require([c["path"] for c in candidates] == expected and
                [c["status"] for c in candidates] == ["failed"]*(len(expected)-1) + ["cached" if i else "opened"] and
                all(c["pathCached"] == bool(i) for c in candidates), candidates)
        require((result["path"], result["device"], result["inode"], result["sha256"]) ==
                (str(selected), stat.st_dev, stat.st_ino, hashlib.sha256(selected.read_bytes()).hexdigest()), result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--directory", required=True, type=Path)
    parser.add_argument("--runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    d = check.work
    source, shadow, fallback, headers, blocked = setup(d, check.sysroot)
    check.base[1:1] = [f"-I{shadow.parent}", f"-I{fallback.parent}"]
    check.base.extend(["-nostdinc", "-nostdinc++"])
    for label, number in (("fallback", 10), ("created", 11), ("replaced", 12), ("restored", 10)):
        if label == "created":
            put(shadow, "constexpr int choice = 11;\n")
        elif label == "replaced":
            before = shadow.stat()
            temp = put(d/"new.hpp", "constexpr int choice = 12;\n")
            os.utime(temp, ns=(before.st_atime_ns, before.st_mtime_ns))
            os.replace(temp, shadow)
            after = shadow.stat()
            require(before.st_ino != after.st_ino and before.st_size == after.st_size
                    and before.st_mtime_ns == after.st_mtime_ns, "replacement was not controlled")
        elif label == "restored":
            shadow.unlink()
        selected = shadow if shadow.exists() else fallback
        trace = d / f"{label}.trace.json"
        obj = check.compile_source(source, label, flags=[f"--native-include-trace={trace}"],
                                   external_inputs=[*headers, selected])
        report = json.loads(trace.read_bytes())
        require(report["object"] == str(obj), "wrong object")
        inspect(report, json.loads((d / f"{label}.deps.json").read_bytes()), source, shadow, fallback, blocked)
        check.link_and_run(label, [obj], expected=number+32)


if __name__ == "__main__":
    main()
