#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""B7. Run real CX ordinary-native edits on the CXC Cpp2 source mapper and its unchanged unit."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
PACKAGE = "cpp2-source-map"
CASE = PACKAGE + "/unit"
IMPLEMENTATION = "dev/src/driver/native_cpp2_source_map.cpp"
INTERFACE = "dev/src/driver/native_cpp2_source_map.h"
OUTSIDE = "dev/src/driver/native_cpp2.h"
TEST = "dev/tests/native_cpp2_source_map_unit.cpp"
UNITS = (IMPLEMENTATION, TEST)
FILES = (*UNITS, INTERFACE, OUTSIDE)
STDOUT = b"NATIVE_CPP2_SOURCE_MAP_UNIT_PASS copied=14 anchored=2 unmapped=1 segments=6\n"
MANIFEST = f'''[package]
name = "{PACKAGE}"
version = "0.1.0"
cpp = 29
[toolchain]
compiler = "cxc"
channel = "preview"
[native]
kind = "test"
label = "unit"
output = "{PACKAGE}"
modules = false
sources = ["{IMPLEMENTATION}", "{TEST}"]
[native.common]
includes = ["dev/src"]
'''
PHASES = ("warm", "unobserved", "body", "layout", "broken", "restored")
EXPECTED = {"warm": (), "unobserved": (), "body": (IMPLEMENTATION,), "layout": UNITS,
            "broken": (IMPLEMENTATION,), "restored": ()}
BAD = b"missing_cpp2_segment_midpoint()"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def digest(path):
    return sha(Path(path).read_bytes())


def read(path):
    return json.loads(Path(path).read_bytes())


def save(path, data):
    path.write_text(json.dumps(data, sort_keys=True, separators=(",", ":")) + "\n")


def revision(body=False, layout=False, outside=False, broken=False):
    files = {name: (ROOT / name).read_bytes() for name in FILES}

    def edit(name, before, after):
        require(files[name].count(before) == 1, "source changed at edit point " + name)
        files[name] = files[name].replace(before, after)

    # Both pivots are inside the nonempty [first,last) interval. Only
    # segment(), not the independent line search, changes its tie break.
    if body or broken:
        pivot = BAD if broken else b"first+(last-first-1)/2"
        tail = b";\n        const auto& span=segments_[at];"
        edit(IMPLEMENTATION, b"const size_t at=first+(last-first)/2" + tail,
             b"const size_t at=" + pivot + tail)
    if layout:
        edit(INTERFACE, b"uint32_t offset=0,line=0,column=0;", b"uint32_t offset=0,line=0; uint64_t column=0;")
    if outside:
        edit(OUTSIDE, b"max_depth=64;", b"max_depth=65;")
    return {**files, "cx.toml": MANIFEST.encode()}


def sequence(rounds):
    yield "base", "base", "initial", revision()
    for i in range(rounds):
        # Alternate insertion/removal to start every pair with one real
        # change, without manufacturing a reset build between rounds.
        old = bool(i % 2)
        new = not old
        for phase in PHASES:
            index = PHASES.index(phase)
            files = revision(new if index >= 2 else old, new if index >= 3 else old,
                             new if index >= 1 else old, phase == "broken")
            order = ("cold", "incremental") if old else ("incremental", "cold")
            for mode in order:
                yield f"{i+1:02}-{phase}-{mode}", phase, mode, files


def write_files(root, files):
    for name, data in files.items():
        path = root / name
        path.parent.mkdir(exist_ok=True, parents=True)
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)


def invocation(a):
    return [str(a.cx), "test", "--offline", "--json", "-j", "1", "--mode", "ordinary-native",
            "--bootstrap-stage", "S40", "--compiler", "cxc", "--compile-device", "cpu", "--impact"]


def settings(a):
    return {"command": invocation(a), "cx": digest(a.cx), "cxc": digest(a.compiler),
            "compiler": str(a.compiler), "abi": digest(a.abi), "rounds": a.rounds,
            "sources": {name: sha(data) for name, data in revision().items()},
            "runner": str(a.runner) if a.runner else None, "runnerSha256": digest(a.runner) if a.runner else None}


def snapshot(root, folder):
    from s40_native_cx_self_use import generation_digest
    folder.mkdir()
    dag = root / ".cx/native-dag"
    products = {}
    if dag.exists():
        for path in dag.iterdir():
            require(not path.name.startswith("."), "uncommitted generation in " + str(dag))
            products[path.name] = generation_digest(path)
    for item in (root / ".cx/native-incremental").glob("*.json"):
        shutil.copyfile(item, folder / item.name)
    save(folder / "state", {"products": products, "receipts": {p.name: digest(p) for p in folder.glob("*.json")}})


def command(a, step):
    return ([str(a.runner)] if a.runner else []) + [
        "/usr/bin/time", "-f", "%U %S %M %e", "-o", str(step / "usage"),
        str(a.strace), "--seccomp-bpf", "-f", "-s", "262144", "-e", "trace=execve,execveat,connect,chdir",
        "-o", str(step / "trace"), *invocation(a)]


def execute(a, step, root):
    # Run the time meter inside the same Linux runner as strace and CX.
    # The outer monotonic clock includes launcher and capture overhead.
    env = {"CX_CXC": str(a.compiler), "CX_NATIVE_ABI_FILE": str(a.output / "abi.json"),
           "CX_PRODUCT": str(a.cx), "PATH": str(a.compiler.parent), "LC_ALL": "C", "NO_COLOR": "1"}
    for key in ("HOME", "USER", "XDG_RUNTIME_DIR"):
        if key in os.environ:
            env[key] = os.environ[key]
    argv = command(a, step)
    start = time.monotonic_ns()
    load_before = os.getloadavg()
    result = subprocess.run(argv, cwd=root, env=env, capture_output=True, timeout=180)
    elapsed = time.monotonic_ns() - start
    (step / "stdout").write_bytes(result.stdout)
    (step / "stderr").write_bytes(result.stderr)
    save(step / "action.json", {"elapsedNs": elapsed, "argv": argv, "exit": result.returncode,
         "loadAverage": load_before, "startedUnixNs": time.time_ns() - elapsed,
         "digests": {k: digest(step / k) for k in ("stdout", "stderr", "trace", "usage")}})
    print(step.name, "exit", result.returncode, f"{elapsed/1e6:.1f} ms", flush=True)
    return result.returncode


def record(a):
    root = a.output / "project"
    a.output.mkdir(exist_ok=False, parents=True)
    root.mkdir()
    shutil.copyfile(a.abi, a.output / "abi.json")
    save(a.output / "settings.json", settings(a))
    save(a.output / "environment.json", {"platform": list(os.uname()), "cpuCount": os.cpu_count(),
        "jobs": 1, "startedUnixNs": time.time_ns(), "loadAverage": os.getloadavg(),
        "memory": [line for line in Path("/proc/meminfo").read_text().splitlines()
                   if line.startswith(("MemTotal:", "MemAvailable:"))]})
    cache = root / ".cx"
    parked = a.output / "held"
    for title, phase, mode, files in sequence(a.rounds):
        step = a.output / title
        step.mkdir()
        write_files(step, files)
        write_files(root, files)
        if mode == "cold":
            cache.rename(parked)
        try:
            snapshot(root, step / "before")
            code = execute(a, step, root)
            snapshot(root, step / "after")
            require(code == int(phase == "broken"), f"unexpected status at {step}")
        finally:
            if mode == "cold":
                # Keep the cold receipt separate. The immutable published
                # products stay available at their original absolute paths.
                isolated = step / "isolated"
                if cache.exists():
                    cache.rename(isolated)
                parked.rename(cache)
                dag = isolated / "native-dag"
                if dag.exists():
                    for item in dag.iterdir():
                        destination = cache / "native-dag" / item.name
                        require(not destination.exists() and not item.name.startswith("."), "generation collision")
                        item.rename(destination)
    write_files(root, revision())


def state(root, folder, seen):
    from s40_native_cx_self_use import generation_digest
    saved = read(folder / "state")
    require(saved["receipts"] == {p.name: digest(p) for p in folder.glob("*.json")}, "cache snapshot changed")
    for key, fingerprint in saved["products"].items():
        require(Path(key).name == key and not key.startswith("."), "bad generation key")
        if key not in seen:
            seen[key] = generation_digest(root / ".cx/native-dag" / key)
        require(seen[key] == fingerprint, "generation changed")
    return saved


def cost(step, action):
    usage = (step / "usage").read_text().splitlines()[-1].split()
    user, system, rss, wall = map(float, usage)
    require(all(math.isfinite(n) and n >= 0 for n in (user, system, wall, rss)) and rss > 0 and
            type(action["elapsedNs"]) is int and action["elapsedNs"] > 0, "invalid measurement")
    return {"elapsedNs": action["elapsedNs"], "wallSeconds": wall, "userSeconds": user,
            "systemSeconds": system, "maxRssKiB": int(rss)}


def check_compiles(a, step, report, compiles, expected, previous):
    from native_bootstrap_evidence import option, published_path
    from s40_native_cx_self_use import RevisionAudit
    root = a.output / "project"
    abi = read(a.abi)
    revisions = {root / name: step / name for name in FILES}
    audit = RevisionAudit([root, a.compiler.parent.parent / "sysroot", *map(Path, abi["includeDirectories"])], revisions)
    units = report["units"]
    require([u["source"] for u in units] == [str(root / name) for name in UNITS], "different source closure")
    impact = report["impact"]
    ids = [f"tu/{PACKAGE}/{name}" for name in expected]
    plans = impact["checkPlan"]
    require(impact["schema"] == "cx.native-impact.v1" and impact["executionGranularity"] == "translation-unit"
            and impact["compiledUnits"] == ids == [c["unit"] for c in plans]
            and impact["reusedUnits"] == len(UNITS)-len(ids) and impact["requestedTests"] == [PACKAGE]
            and impact["linkedTargets"] == ([PACKAGE] if expected else []), "unbound impact plan")
    events = {option(e["argv"], "-c"): (e, entry) for e, entry in zip(compiles, plans)}
    for i, name in enumerate(UNITS):
        u = units[i]
        require(u["package"] == PACKAGE and u["mode"] == "ordinary-native", "wrong compile profile")
        if name not in expected:
            require(u == dict(previous["units"][i], state="reused", microseconds=0), "missing reuse for " + name)
            continue
        event, plan = events[u["source"]]
        argv = event["argv"]
        require(u["state"] == "compiled" and option(argv, "-o") == u["stagedObject"] and
                published_path(u, u["stagedObject"]) == Path(u["object"]) and
                published_path(u, option(argv, "--diagnostic-facts")) == Path(u["diagnosticReport"]) and
                published_path(u, option(argv, "--impact-facts")) == Path(u["impactReport"]), "staging path mismatch")
        row = dict(u, argv=argv, cwd=event.get("cwd", str(root)), sourceSha256=digest(step / name),
                   diagnosticFacts=u["diagnosticReport"], dependencyFacts=u["dependencyReport"])
        audit.object(row, row["sourceSha256"])
        deps = {item["path"] for item in read(u["dependencyReport"])["inputs"]}
        require(str(root / INTERFACE) in deps and str(root / OUTSIDE) not in deps, "wrong observed header set")
        facts = read(u["impactReport"])
        require(digest(u["impactReport"]) == u["impactSha256"] and facts["accepted"] is True and
                facts["schema"] == "cxc.native-impact-facts.v1" and facts["source"] == u["source"] and
                facts["scope"] == "ordinary-tu-v1" and facts["safety"] == "ordinary-native" and
                facts["work"] == plan["work"], "impact facts mismatch")
        definitions = facts["definitionFacts"]
        if not definitions["complete"]:
            require(plan["scope"] == "translation-unit" and plan["reason"] in definitions["fallbackReasons"],
                    "incomplete observation treated as a definition proof")
        if facts["work"]["truncated"]:
            require(not definitions["complete"] and "observation-budget" in definitions["fallbackReasons"],
                    "truncated observation reused as complete")
        if previous:
            require(previous["units"][i]["objectSha256"] != u["objectSha256"], "no changed object for " + name)


def check_success(a, step, doc, trace, compiles, links, expected, previous):
    from native_bootstrap_evidence import option, physical_elf, published_path, shared_objects
    from native_schedule_evidence import verify_schedule
    from s40_native_cx_self_use import measured_work
    report = doc["build"]
    require(report["nativePackageMode"] == "ordinary-native" and report["bootstrapStage"] == "S40"
            and report["plan"]["roots"] == [PACKAGE] and
            all(digest(row["path"]) == row["digest"] for row in report["abiInputs"]), "wrong plan or ABI")
    verify_schedule(report, 1)
    measured_work(report, len(UNITS), len(expected), 0, bool(expected))
    if not previous:
        require(report["incremental"]["cacheWork"]["matchHits"] == 0, "cold build reused work")
    check_compiles(a, step, report, compiles, expected, previous)
    app = Path(report["outputs"][PACKAGE])
    obj = [u["object"] for u in report["units"]]
    details = report["linkDetails"][PACKAGE]
    binary = digest(app)
    require(physical_elf(app, 2) > 0 and app.parent.parent == a.output / "project/.cx/native-dag" and
            binary == details["outputSha256"] and report["packageObjects"][PACKAGE] == obj,
            "wrong product or link order")
    if expected:
        argv = links[0]["argv"]
        move = {"stagedOutput": option(argv, "-o"), "output": str(app)}
        facts = read(published_path(move, option(argv, "--link-facts")))
        inputs = [arg if arg in obj else str(published_path(move, arg)) for arg in argv if arg.endswith((".o", ".a"))]
        require(inputs == obj and facts == details["nativeLink"] and facts["proof"]["accepted"] and
                argv[1:] == report["links"][PACKAGE] + ["--link-facts", option(argv, "--link-facts")],
                "unexpected link inputs")
        shared_objects(argv, facts["proof"])
    else:
        require(report["outputs"] == previous["outputs"] and not report["links"], "cached image changed")
    children = trace["unexpectedProcesses"]
    require(len(children) == 1 and children[0]["argv"] == [str(app)] and children[0]["exe"] == str(app)
            and children[0]["exitCode"] == 0, "the actual test image was not run exactly once")
    case = doc["cases"][CASE]
    require((doc["passed"], doc["failed"], doc["skipped"]) == (1, 0, 0) and list(doc["cases"]) == [CASE]
            and case["programId"] == binary and case["status"] == 0 and case["stdoutSha256"] == sha(STDOUT)
            and case["stderrSha256"] == sha(b""), "actual test behavior differs")
    impact = report["impact"]
    plan, = impact["testPlan"]
    require(impact["testReuse"] == "unbounded-native-inputs" and plan["case"] == CASE and
            plan["observed"] is True and plan["outcome"] == "passed" and plan["programId"] == binary,
            "test execution not reflected in impact plan")
    diagnostics = [read(u["diagnosticReport"]) for u in report["units"]]
    require(all(d["accepted"] and d["complete"] and not d["diagnostics"] for d in diagnostics),
            "unexpected successful diagnostics")
    return {"diagnostics": diagnostics, "objects": [digest(o) for o in obj], "image": binary,
            "impacts": [digest(u["impactReport"]) for u in report["units"]],
            "test": {k: case[k] for k in ("status", "stdoutSha256", "stderrSha256")}}


def verify(a):
    from native_bootstrap_evidence import option, trace_summary
    output = a.output
    root = output / "project"
    require(read(output / "settings.json") == settings(a) and digest(output / "abi.json") == digest(a.abi),
            "tool, ABI or checkout changed")
    require(all((root / f).read_bytes() == data for f, data in revision().items()), "workspace not restored")
    results, signatures, groups, seen = {}, {}, {}, {}
    previous = None
    active = {"products": {}, "receipts": {}}
    empty = {"products": {}, "receipts": {}}
    for title, phase, mode, files in sequence(a.rounds):
        step = output / title
        require(all((step / f).read_bytes() == data for f, data in files.items()), "changed revision " + title)
        before, after = state(root, step / "before", seen), state(root, step / "after", seen)
        require(before == (empty if mode == "cold" else active), "wrong initial cache at " + title)
        action = read(step / "action.json")
        require(action["digests"] == {k: digest(step / k) for k in ("trace", "usage", "stdout", "stderr")},
                "inputs to replay changed at " + title)
        actual = invocation(a)
        require(action["argv"] == command(a, step), "command changed at " + title)
        trace, compiles, links = trace_summary(step / "trace", actual, root, a.compiler)
        failed = phase == "broken"
        expected = EXPECTED[phase] if mode == "incremental" or failed else UNITS
        require(action["exit"] == trace["tracedExitCode"] == int(failed) and not trace["catalogProbes"]
                and not trace["moduleScans"] and not trace["externalConnectAttempts"]
                and [option(e["argv"], "-c") for e in compiles] == [str(root / n) for n in expected]
                and len(links) == int(not failed and bool(expected)), "incorrect action set at " + title)
        for e in compiles + links:
            argv = e["argv"]
            macros = [argv[i+1] if flag == "-D" else flag[2:] for i, flag in enumerate(argv)
                      if flag.startswith("-D")]
            require("--backend=native" in argv and "--strict" not in argv and e["exitCode"] == int(failed)
                    and not any(arg.startswith("--typed-facts") for arg in argv)
                    and all(macro.split("=", 1)[0] != "NDEBUG" for macro in macros),
                    "wrong producer mode or disabled assertions")
            if "-c" in argv:
                for flag in ("--dependency-facts", "--impact-facts", "--diagnostic-facts"):
                    require(option(argv, flag), "missing compile flag " + flag)
        doc = read(step / "stdout")
        result = dict(cost(step, action), phase=phase, mode=mode, compiled=list(expected), links=len(links))
        if failed:
            diagnostic = doc["diagnosticFacts"]
            issue, = diagnostic["diagnostics"]
            line = next(i for i, text in enumerate(files[IMPLEMENTATION].splitlines(), 1) if BAD in text)
            column = files[IMPLEMENTATION].splitlines()[line - 1].index(BAD) + 1
            require(not trace["unexpectedProcesses"] and after == before and not doc.get("outputs") and
                    doc["error"]["code"] == "compiler" and doc["status"] == "failed" and
                    not diagnostic["accepted"] and diagnostic["complete"] and issue["severity"] == "error"
                    and diagnostic["diagnosticCount"] == 1 and diagnostic["omittedDiagnostics"] == 0
                    and issue["location"]["file"] == str(root / IMPLEMENTATION) and issue["location"]["line"] == line
                    and issue["location"]["column"] == column and issue["stage"] == "semantic"
                    and issue["message"] == "undeclared function name", "unexpected rejection or publication")
            signature = {"diagnostics": diagnostic}
        else:
            report = doc["build"]
            signature = check_success(a, step, doc, trace, compiles, links, expected,
                                      previous if mode == "incremental" else None)
            result["cache"] = report["incremental"]["cacheWork"]
            result["checks"] = report["impact"]["checkPlan"]
            result["testPlan"] = report["impact"]["testPlan"]
            result["compiledInputBytes"] = sum(read(u["dependencyReport"])["inputBytes"]
                                                for u in report["units"] if u["state"] == "compiled")
            product = Path(report["outputs"][PACKAGE])
            require(product.parent.name in after["products"] and after["receipts"] and
                    (after == before if not expected else
                     set(after["products"]) - set(before["products"]) == {product.parent.name}),
                    "wrong publication at " + title)
            if mode != "cold":
                previous = report
        if mode == "cold":
            require(not (set(active["products"]) & set(after["products"])), "generation reused in cold build")
            active = {"products": {**active["products"], **after["products"]}, "receipts": active["receipts"]}
        else:
            active = after
        result["signature"] = signature
        results[title] = result
        if mode != "initial":
            key = title.rsplit("-", 1)[0]
            if key in signatures:
                require(signature == signatures.pop(key), "incremental and cold results differ at " + key)
            else:
                signatures[key] = signature
            groups.setdefault(phase + "-" + mode, []).append(result)
    require(not signatures, "missing cold comparison")
    final = root / ".cx/native-dag"
    require({p.name for p in final.iterdir()} == set(active["products"]) and
            {p.name: digest(p) for p in (root / ".cx/native-incremental").glob("*.json")} == active["receipts"],
            "unrecorded generation or modified receipt at end of campaign")
    summary = {}
    for k, samples in groups.items():
        summary[k] = {}
        for metric in ("elapsedNs", "wallSeconds", "userSeconds", "systemSeconds", "maxRssKiB"):
            seq = sorted(r[metric] for r in samples)
            summary[k][metric] = {"median": statistics.median(seq), "p95": seq[math.ceil(len(seq)*.95)-1]}
    doc = {"schema": "cxc.production-edit-comparison.v1", "rounds": a.rounds, "pairs": a.rounds*len(PHASES),
           "summary": summary, "results": results}
    if (output / "results.json").exists():
        require(read(output / "results.json") == doc, "summary drift")
    else:
        require(not a.verify_only, "missing recorded summary")
        save(output / "results.json", doc)
    print("PASS", len(results), "CX test invocations,", doc["pairs"], "matching cold/incremental pairs")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", required=True, type=Path, help="installed CXC driver")
    p.add_argument("--cx", required=True, type=Path)
    p.add_argument("--cx-source", type=Path, default=ROOT.parent / "CX", help="matching CX checkout with audit helpers")
    p.add_argument("--abi", required=True, type=Path, help="selected Linux ABI descriptor")
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--runner", type=Path)
    p.add_argument("--strace", type=Path, default=Path("/usr/bin/strace"))
    p.add_argument("--rounds", type=int, choices=range(1, 11), default=5)
    reuse = p.add_mutually_exclusive_group()
    reuse.add_argument("--verify-only", action="store_true", help="audit recorded evidence without running CX")
    reuse.add_argument("--replay", action="store_true", help="validate existing raw actions and write a missing summary")
    a = p.parse_args()
    for key in ("compiler", "cx", "cx_source", "abi", "runner", "strace"):
        if getattr(a, key):
            setattr(a, key, getattr(a, key).resolve(strict=True))
    a.output = a.output.resolve()
    sys.path.insert(0, str(a.cx_source / "tests"))
    sys.path.insert(0, str(a.cx_source / "tools"))
    require(set(read(a.abi)["libraries"]) == {"c"}, "expected the selected libc-only target ABI")
    if not a.verify_only and not a.replay:
        record(a)
    verify(a)


if __name__ == "__main__":
    main()
