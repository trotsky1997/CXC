#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Focused Strict mutable reborrow checks; rejected controls are never run.

All inputs use ordinary include paths. --arena-source accepts the unchanged
frozen strict_write_reborrowed_span_limit.cpp beside its support directory.
An Arena positive rejected by the candidate remains a failed positive.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import time


SAFETY = ("CX2001", "CX2008", "CX2004", "CX2003")
CRASH = re.compile(r"internal compiler error|segmentation fault|access violation|"
                   r"please submit a full bug report|stack dump|unhandled exception", re.I)
UNRELATED = re.compile(r"unrecognized command-line option|unknown argument|"
                       r"no such file or directory|cannot execute|cannot find -l|"
                       r"undefined reference|fatal error:", re.I)


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--baseline-cxc", type=Path)
    parser.add_argument("--work", type=Path, required=True, help="new directory; never reused")
    parser.add_argument("--json", type=Path, required=True)
    parser.add_argument("--arena-source", type=Path)
    args = parser.parse_args()
    args.work.mkdir(parents=True, exist_ok=False)
    root = args.work.resolve()
    out = args.json.resolve()
    out.parent.mkdir(parents=True, exist_ok=True)
    for name in ("cases", "include", "bin", "records", "tmp"):
        (root / name).mkdir()
    flags = ["-std=c++23", "-fcx-safety=strict"]
    records, cases, pins = [], [], {}
    report = dict(format="cxc-strict-reborrow-checks/1", ok=False, complete=False,
                  flags=flags, work=str(root), records=records, cases=cases, pins=pins,
                  negativeProgramsExecuted=0, wholeEngineRebuild=False,
                  scope="One mutable child, NLL then parent recovery; no disjoint-allocation claim.")

    def save():
        out.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    def pin(path, category):
        path = path.resolve(strict=True)
        value = digest(path)
        old = pins.get(str(path))
        if old is not None and old["sha256"] != value:
            raise RuntimeError("input changed during checks: " + str(path))
        pins[str(path)] = dict(sha256=value, bytes=path.stat().st_size, category=category)
        return path

    def compiler(path, label):
        cxc = pin(path, label + "-driver")
        sdk = cxc.parent.parent
        suffix = ".exe" if os.name == "nt" else ""
        frontends = list((sdk / "libexec/gcc").glob("*/*/cc1plus" + suffix))
        if len(frontends) != 1:
            raise RuntimeError("expected exactly one SDK frontend: " + str(sdk))
        pin(frontends[0], label + "-frontend")
        pin(sdk / "share/cxc/sdk.json", label + "-manifest")
        generation = sdk / "share/cxc/gcc-source.json"
        if generation.is_file():
            pin(generation, label + "-generation")
        for name in ("span", "array", "cstddef", "expected", "vector"):
            for header in (sdk / "include/c++").glob("*/" + name):
                if header.is_file():
                    pin(header, label + "-selected-standard-header")
        env = {k: v for k, v in os.environ.items() if not k.startswith("CX_") and k not in
               ("CPATH", "CPLUS_INCLUDE_PATH", "C_INCLUDE_PATH", "LIBRARY_PATH",
                "COMPILER_PATH", "GCC_EXEC_PREFIX", "LD_PRELOAD")}
        env.update(PATH=str(sdk / "bin") + os.pathsep + env.get("PATH", ""),
                   SOURCE_DATE_EPOCH="1797120000", TZ="UTC", LC_ALL="C", LANG="C",
                   NO_COLOR="1", TMPDIR=str(root / "tmp"), TEMP=str(root / "tmp"), TMP=str(root / "tmp"))
        if os.name == "posix":
            env["LD_LIBRARY_PATH"] = str(sdk / "lib64")
        return dict(cxc=cxc, sdk=sdk, label=label, env=env)

    def invoke(label, tool, argv, *, expected="accept", runtime=False):
        started = time.monotonic()
        stdout, stderr, failure = "", "", None
        try:
            proc = subprocess.run(list(map(str, argv)), cwd=root, env=tool["env"],
                                  capture_output=True, text=True, errors="replace",
                                  timeout=15 if runtime else 150)
            code, stdout, stderr = proc.returncode, proc.stdout, proc.stderr
        except (OSError, subprocess.TimeoutExpired) as error:
            code, failure = None, repr(error)
        output = stdout + stderr
        primary = [line.split(": error:", 1)[1].strip()
                   for line in output.splitlines() if ": error:" in line]
        safety_rejection = (code == 1 and bool(primary) and not CRASH.search(output)
                            and not UNRELATED.search(output)
                            and all(any("[" + item + "]" in line for item in SAFETY)
                                    for line in primary))
        accepted = code == 0 and not CRASH.search(output) and failure is None
        passed = accepted if expected == "accept" else safety_rejection
        if expected == "observe-baseline":
            passed = accepted or safety_rejection
        number = len(records) + 1
        prefix = root / "records" / (str(number).zfill(3) + "-" + label)
        stdout_path = Path(str(prefix) + ".stdout.txt")
        stderr_path = Path(str(prefix) + ".stderr.txt")
        stdout_path.write_text(stdout, encoding="utf-8")
        stderr_path.write_text(stderr, encoding="utf-8")
        row = dict(label=label, compiler=tool["label"], argv=list(map(str, argv)),
                   cwd=str(root), expected=expected, runtime=runtime, exitCode=code,
                   passed=bool(passed), disposition="accepted" if accepted else
                   "safety-rejected" if safety_rejection else "unexpected-failure",
                   safetyCodes=sorted(set(re.findall(r"\bCX\d{4}\b", output))),
                   allowedSafetyCodes=list(SAFETY) if expected != "accept" else [],
                   stdout=stdout, stderr=stderr, failure=failure,
                   stdoutFile=str(stdout_path), stdoutSha256=digest(stdout_path),
                   stderrFile=str(stderr_path), stderrSha256=digest(stderr_path),
                   seconds=time.monotonic() - started)
        records.append(row)
        save()
        return row

    def source(name, text):
        path = root / "cases" / (name + ".cpp")
        path.write_text(text, encoding="utf-8")
        return pin(path, "generated-source")

    try:
        candidate = compiler(args.cxc, "candidate")
        baseline = compiler(args.baseline_cxc, "baseline") if args.baseline_cxc else None
        header = root / "include/reborrow_support.hpp"
        header.write_text("""#pragma once
#include <array>
#include <cstddef>
#include <span>

struct Borrower {
    std::span<std::byte> view;
    std::size_t marker;
    std::span<std::byte> child() & noexcept { return view.first(1); }
    std::size_t used() const noexcept { return marker; }
    void reset() noexcept { marker = 0; }
};
""", encoding="utf-8")
        pin(header, "generated-header")
        includes = ["-I", root / "include"]
        common = '#include "reborrow_support.hpp"\n'
        positives = {
            "scoped_child_then_parent": """int main() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    { auto child = parent.child(); child[0] = std::byte{0x42}; }
    return parent.used() == 4 ? 0 : 1;
}
""",
            "nll_child_then_parent": """int main() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    auto child = parent.child();
    child[0] = std::byte{0x42};
    return parent.used() == 4 ? 0 : 1;
}
""",
        }
        negatives = {
            "parent_write_while_child_live": """int f() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    auto child = parent.child(); parent.reset();
    child[0] = std::byte{1}; return static_cast<int>(parent.used());
}
""",
            "live_sibling_writes": """int f() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    auto first = parent.child(); auto second = parent.child();
    first[0] = std::byte{1}; second[0] = std::byte{2};
    return static_cast<int>(parent.used());
}
""",
            "independent_same_storage_wrapper": """int f() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    Borrower independent{std::span<std::byte>(storage), 3};
    auto child = parent.child(); child[0] = std::byte{1};
    return static_cast<int>(parent.used() + independent.used());
}
""",
            "escape_backing_scope": """int f() {
    std::span<std::byte> escaped;
    { std::array<std::byte, 8> storage{};
      Borrower parent{std::span<std::byte>(storage), 4};
      auto child = parent.child(); escaped = child; }
    escaped[0] = std::byte{1}; return 0;
}
""",
            "mixed_borrowed_and_owned_subobject": """struct Mixed {
    std::span<std::byte> view; std::byte owned{}; std::size_t marker{4};
    std::span<std::byte> child(bool choose) & noexcept {
        if (choose) return view.first(1);
        return std::span<std::byte>(&owned, 1);
    }
    std::size_t used() const noexcept { return marker; }
};
int f(bool choose) {
    std::array<std::byte, 8> storage{}; Mixed parent{std::span<std::byte>(storage)};
    auto child = parent.child(choose); child[0] = std::byte{1};
    return static_cast<int>(parent.used());
}
""",
            "mixed_borrowed_and_global_const_span": """std::array<std::byte, 8> global_storage{};
const std::span<std::byte> global_view{global_storage};
struct Mixed {
    std::span<std::byte> view; std::size_t marker{4};
    std::span<std::byte> child(bool choose) & noexcept {
        if (choose) return view.first(1);
        return global_view;
    }
    std::size_t used() const noexcept { return marker; }
};
int f(bool choose) {
    std::array<std::byte, 8> storage{}; Mixed parent{std::span<std::byte>(storage)};
    auto child = parent.child(choose); child[0] = std::byte{1};
    return static_cast<int>(parent.used());
}
""",
            "borrowed_field_rebound_then_returned": """struct Rebinding {
    std::span<std::byte> view; std::size_t marker{4};
    std::span<std::byte> child(std::span<std::byte> replacement) & noexcept {
        view = replacement; return view.first(1);
    }
    std::size_t used() const noexcept { return marker; }
};
int f() {
    std::array<std::byte, 8> storage{}, other{};
    Rebinding parent{std::span<std::byte>(storage)};
    auto child = parent.child(std::span<std::byte>(other));
    child[0] = std::byte{1}; return static_cast<int>(parent.used());
}
""",
            "aggregate_metadata_rebinds_span": """int f() {
    std::array<std::byte, 8> storage{}, other{};
    Borrower parent{std::span<std::byte>(storage),
                    (parent.view = std::span<std::byte>(other), std::size_t{4})};
    auto child = parent.child(); child[0] = std::byte{1};
    return static_cast<int>(parent.used());
}
""",
            "parent_rebound_to_new_family": """int f() {
    std::array<std::byte, 8> storage{};
    Borrower parent{std::span<std::byte>(storage), 4};
    auto child = parent.child();
    parent = Borrower{std::span<std::byte>(storage), 5};
    child[0] = std::byte{1}; return static_cast<int>(parent.used());
}
""",
            "backing_container_invalidated": """#include <vector>
int f() {
    std::vector<std::byte> storage(8);
    Borrower parent{std::span<std::byte>(storage), 4};
    auto child = parent.child(); storage.resize(64);
    child[0] = std::byte{1}; return static_cast<int>(parent.used());
}
""",
        }
        suffix = ".exe" if os.name == "nt" else ".out"
        for name, body in positives.items():
            path = source(name, common + body)
            exe = root / "bin" / (name + suffix)
            row = invoke(name + "-compile", candidate,
                         [candidate["cxc"], *flags, *includes, path, "-o", exe])
            run = invoke(name + "-run", candidate, [exe], runtime=True) if row["passed"] else None
            cases.append(dict(id=name, kind="positive", source=str(path), sourceSha256=digest(path),
                              passed=row["passed"] and run is not None and run["passed"]))
            if baseline:
                invoke(name + "-baseline", baseline,
                       [baseline["cxc"], *flags, *includes, "-fsyntax-only", path],
                       expected="observe-baseline")
        for name, body in negatives.items():
            path = source(name, common + body)
            row = invoke(name + "-compile", candidate,
                         [candidate["cxc"], *flags, *includes, "-fsyntax-only", path],
                         expected="safety-reject")
            cases.append(dict(id=name, kind="negative-compile-only", source=str(path),
                              sourceSha256=digest(path), passed=row["passed"]))
        if args.arena_source:
            arena_source = pin(args.arena_source, "frozen-arena-source")
            frozen = arena_source.parent
            support = frozen / "support"
            if not support.is_dir():
                raise RuntimeError("frozen Arena source must be beside support/: " + str(frozen))
            snapshot = frozen / "snapshot.json"
            arena_inputs = {}
            if snapshot.is_file():
                pin(snapshot, "frozen-snapshot")
                metadata = json.loads(snapshot.read_bytes())
                for name, expected_hash in metadata["files"].items():
                    relative = Path(name)
                    if relative.is_absolute() or ".." in relative.parts:
                        raise RuntimeError("invalid frozen snapshot path: " + name)
                    path = pin(frozen / relative, "frozen-snapshot-input")
                    if digest(path) != expected_hash:
                        raise RuntimeError("frozen snapshot mismatch: " + str(path))
                    arena_inputs[name] = dict(path=str(path), sha256=expected_hash)
            else:
                for header_path in support.rglob("*.hpp"):
                    pin(header_path, "frozen-header")
            report["arena"] = dict(source=str(arena_source), sourceSha256=digest(arena_source),
                                   support=str(support), inputs=arena_inputs,
                                   expected="accept; any safety rejection is an unresolved positive")
            arena_flags = [*flags, "-I", support]
            syntax = invoke("frozen-arena-syntax", candidate,
                            [candidate["cxc"], *arena_flags, "-fsyntax-only", arena_source])
            entry = source("arena_entry", "int f();\nint main() { return f() == 4 ? 0 : 1; }\n")
            linked = run = None
            if syntax["passed"]:
                exe = root / "bin" / ("frozen-arena" + suffix)
                linked = invoke("frozen-arena-two-tu-link", candidate,
                                [candidate["cxc"], *arena_flags, arena_source, entry, "-o", exe])
                if linked["passed"]:
                    run = invoke("frozen-arena-run", candidate, [exe], runtime=True)
            cases.append(dict(id="frozen-arena", kind="positive-exact-original-source",
                              source=str(arena_source), sourceSha256=digest(arena_source),
                              entrySource=str(entry), entrySourceSha256=digest(entry),
                              passed=bool(syntax["passed"] and linked and linked["passed"]
                                          and run and run["passed"])))
            if baseline:
                invoke("frozen-arena-baseline", baseline,
                       [baseline["cxc"], *arena_flags, "-fsyntax-only", arena_source],
                       expected="observe-baseline")
        changed = [path for path, item in pins.items() if digest(Path(path)) != item["sha256"]]
        if changed:
            raise RuntimeError("pinned inputs changed: " + repr(changed))
        report.update(complete=True, ok=all(case["passed"] for case in cases)
                      and all(row["passed"] for row in records),
                      compileCalls=sum(not row["runtime"] for row in records),
                      runtimeCalls=sum(row["runtime"] for row in records))
    except Exception as error:
        report.update(ok=False, failure=repr(error))
    finally:
        save()
    print(json.dumps(dict(ok=report["ok"], complete=report["complete"],
                          compileCalls=report.get("compileCalls", 0),
                          runtimeCalls=report.get("runtimeCalls", 0), json=str(out))))
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
