#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check the Lean model, direct helpers, compiler ABI and optional A/A + ABBA measurements."""
import argparse
from collections import Counter
import hashlib
import itertools
import json
import os
from pathlib import Path
import random
import shutil
from statistics import mean, median
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
MODEL = ROOT / "formal/Division"
SOURCE = ROOT / "sdk/runtime/integer.cpp"
FLAGS = ["-std=c++29", "-ffreestanding", "-nostdinc", "-fno-stack-protector", "-fno-exceptions",
         "-fno-rtti", "-fno-builtin", "-fno-tree-loop-distribute-patterns"]
NAMES = ("divti3", "modti3", "divmodti4", "udivti3", "umodti3", "udivmodti4")
RENAME = [f"-D__{name}=trial_{name}" for name in NAMES]
LIMIT = 1 << 128
TOP = LIMIT // 2


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def invoke(args, cwd=MODEL, *, stdin=None, code=0):
    p = subprocess.run(args, cwd=cwd, text=True, encoding="utf-8", errors="replace",
                       capture_output=True, timeout=480, input=stdin)
    require(p.returncode == code, f"{args} exited {p.returncode}\n{p.stderr}\n{p.stdout[-1800:]}")
    return p.stdout


def digest(data):
    return hashlib.sha256(data).hexdigest()


def samples():
    edges = set(range(11))
    for k in (7, 8, 15, 16, 31, 32, 33, 63, 64, 65, 95, 96, 126, 127, 128):
        edges.update((1 << k) + i for i in (-1, 0, 1) if (1 << k) + i < LIMIT)
    pairs = set(itertools.product(edges, repeat=2))
    rng = random.Random(0xD149)
    for bit in range(128):
        pairs.update(((LIMIT - 1, 1 << bit), (TOP, 1 << bit), (TOP + 1, LIMIT - (1 << bit))))
        for _ in range(8):
            a, b = rng.getrandbits(128), rng.getrandbits(128) >> bit
            pairs.update(((a, b), (a, -b % LIMIT)))
    for a, b in sorted(pairs):
        yield "U", a, b
        yield "S", a if a < TOP else a - LIMIT, b if b < TOP else b - LIMIT


def reference(kind, a, b):
    if not b or (kind == "S" and a == -TOP and b == -1):
        return None
    q = abs(a) // abs(b)
    if (a < 0) != (b < 0):
        q = -q
    return q, a - q * b


def halves(n):
    return f"{(n % LIMIT) >> 64:x} {n % (1 << 64):x}"


def proof():
    print(invoke(["lake", "build"]).strip(), flush=True)
    audited = invoke(["lake", "env", "lean", "Audit.lean"]).strip()
    print(audited, flush=True)
    cases = list(samples())
    text = "".join(f"{s} {a} {b}\n" for s, a, b in cases)
    lines = invoke(["lake", "env", "lean", "--run", "Eval.lean"], stdin=text).splitlines()
    require(len(lines) == len(cases), "wrong number of Lean results")
    routes = Counter()
    valid, expected = [], []
    peaks = [0, 0]
    for (kind, a, b), row in zip(cases, lines):
        route, old, new, *result = row.split()
        routes[route] += 1
        want = reference(kind, a, b)
        if want is None:
            require(row == "trap 0 0", f"unexpected success for {kind} {a} {b}")
            continue
        q, r = want
        loops = max(0, 2 * abs(q).bit_length() - 1)
        require(tuple(map(int, result)) == want and int(old) == loops and
                int(new) <= 96 and (int(new) < loops if q else int(new) == 0),
                f"wrong arithmetic or cost for {kind} {a} {b} in {row}")
        peaks = [max(peaks[0], loops), max(peaks[1], int(new))]
        valid.append(f"{kind} {halves(a)} {halves(b)}\n")
        expected.append(f"{q % LIMIT:032x} {r % LIMIT:032x}\n")
    require(len(routes) == 8 and peaks == [255, 96], "missing route or extreme input")
    print(f"Lean and Python agree for {len(cases)} inputs, {dict(routes)}", flush=True)
    return ("".join(valid), "".join(expected),
            dict(audited=audited, cases=len(cases), routes=routes, peaks=peaks,
                 casesDigest=digest(text.encode()), targetCases=len(valid)))


def measure(exes, folder, rounds, blocks):
    frozen = {k: digest(v.read_bytes()) for k, v in exes.items()}
    runs, answers = [], {}
    for target in "AB" + "AAAA" + "ABBA" * blocks:
        rows = invoke([exes[target], str(rounds)], folder).splitlines()
        metrics = {}
        for row in rows:
            name, checksum, wall, ticks = row.split()
            require(name not in metrics and answers.setdefault(name, checksum) == checksum,
                    f"benchmark output differs for {name}")
            metrics[name] = dict(wallNs=float(wall), clockNs=float(ticks))
        require(len(metrics) == 8, "missing benchmark group")
        runs.append(dict(target=target, metrics=metrics))
    require(frozen == {k: digest(v.read_bytes()) for k, v in exes.items()}, "changed binary")
    summary = {}
    for name in answers:
        wall = [r["metrics"][name]["wallNs"] for r in runs]

        def change(i):
            return mean(wall[i + 1:i + 3]) / mean([wall[i], wall[i + 3]]) - 1

        paired = [change(i) for i in range(6, len(runs), 4)]
        a, b = (median(t for r, t in zip(runs[6:], wall[6:]) if r["target"] == tag)
                for tag in "AB")
        summary[name] = dict(oldNs=a, newNs=b, calibration=change(2), paired=paired,
                             medianFraction=median(paired))
        print(f"{name:12} {a:9.3f} -> {b:9.3f} ns,  A/A {change(2):+7.1%},"
              f"  ABBA {median(paired):+7.1%}")
    return dict(binary=frozen, checksums=answers, rounds=rounds, callsPerGroup=8192 * rounds,
                blocks=blocks, samples=runs, summary=summary)


def target(args, folder, text, expected):
    compiler = args.cxx
    triple = invoke([compiler, "-dumpmachine"], folder).strip()
    windows = "mingw" in triple
    require(triple.startswith("x86_64-") and (windows or "linux" in triple),
            f"unsupported target {triple}")
    ext = ".exe" if windows else ""
    extra = ["-static"] if windows else []
    target_info = dict(triple=triple, compiler=invoke([compiler, "--version"], folder).splitlines()[0],
                       flags=FLAGS, checked=[])
    public = {"__" + n for n in NAMES}
    sources = {"B": SOURCE}
    if args.baseline:
        sources["A"] = args.baseline
    frozen = {}
    for tag, src in sources.items():
        frozen[tag] = folder / (tag + ".cpp")
        frozen[tag].write_bytes(src.read_bytes())
    target_info["source"] = {k: digest(v.read_bytes()) for k, v in frozen.items()}

    def build(src, obj, *options):
        invoke([compiler, *options, "-c", src, "-o", obj], folder)

    def link(name, *objects):
        result = folder / (name + ext)
        invoke([compiler, *extra, *objects, "-o", result], folder)
        return result

    def undefined(obj):
        return {row.split()[-1] for row in invoke([args.nm, "-u", obj], folder).splitlines()
                if row.strip()}

    # A WSL-to-Windows subprocess can block if both pipes fill at once.
    # Ordinary files also preserve reproducible, line-for-line ABI inputs.
    fixture, answers = folder / "inputs.txt", folder / "results.txt"
    fixture.write_bytes(text.encode("ascii"))
    exes = {}
    for opt in ("-O0", "-O2"):
        options = ["-std=c++23", opt]
        build(HERE / "division.cpp", "probe.o", *options)
        build(HERE.parent / "special/rt_arithmetic.cpp", "arithmetic.o", *options)
        imports = sorted(undefined("probe.o") & public)
        require(imports and any(x.startswith("__u") for x in imports) and
                any(not x.startswith("__u") for x in imports), "missing compiler ABI calls")
        if opt == "-O2" and args.baseline:
            build(HERE / "division_bench.cpp", "bench.o", *options)
        for tag, src in frozen.items():
            build(src, "raw.o", *FLAGS, opt)
            build(src, "trial.o", *FLAGS, opt, *RENAME)
            exports = {row.split()[-1] for row in invoke(
                [args.nm, "-g", "--defined-only", "raw.o"], folder).splitlines() if row.strip()}
            require(public <= exports and not undefined("raw.o") and not undefined("trial.o"),
                    "missing helper or external runtime dependency")
            sections = [r.split() for r in invoke([args.size, "-A", "raw.o"], folder).splitlines()]
            code_bytes = sum(int(r[1]) for r in sections if r and r[0].startswith(".text"))
            require(code_bytes > 0, "missing executable sections")
            # First link with independent system helpers, then let compiler calls
            # resolve to the original, non-renamed CXC entry points.
            host = link("host", "probe.o", "trial.o")
            abi = link("abi", "probe.o", "trial.o", "raw.o")
            for binary in (host, abi):
                answers.write_bytes(b"")
                invoke([binary], folder)
                require(answers.read_text(encoding="ascii") == expected,
                        f"{tag} {opt} {binary.name} mismatch")
            arithmetic = link("arithmetic", "arithmetic.o", "trial.o")
            invoke([arithmetic], folder)
            traps = [*range(12), 15, 16, 17]
            for trap in traps:
                invoke([host, str(trap)], folder, code=77)
            target_info["checked"].append(dict(tag=tag, opt=opt, compilerCalls=imports,
                                               textBytes=code_bytes, traps=len(traps)))
            print(f"{triple} {tag} {opt}, hosted + ABI + rt_arithmetic and {len(traps)} traps OK,"
                  f" {code_bytes} text bytes", flush=True)
            if opt == "-O2" and args.baseline:
                exes[tag] = link(tag + "-bench", "bench.o", "trial.o")
    if exes:
        target_info["timing"] = measure(exes, folder, args.rounds, args.blocks)
    return target_info


def executable(value):
    found = shutil.which(value)
    if not found:
        raise argparse.ArgumentTypeError(f"cannot find {value}")
    return os.path.abspath(found)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument("--cxx", type=executable, help="CXC or the SDK's MinGW cross compiler")
    mode.add_argument("--model-only", action="store_true")
    p.add_argument("--nm", default="nm", help="GNU nm for the target object format")
    p.add_argument("--size", default="size", help="GNU size for the target object format")
    p.add_argument("--baseline", type=Path, help="also verify and measure against this old integer.cpp")
    p.add_argument("--blocks", type=int, default=5)
    p.add_argument("--rounds", type=int, default=48)
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    if args.baseline and args.model_only:
        p.error("baseline measurements require --cxx")
    if args.blocks < 1 or not 1 <= args.rounds <= 10000:
        p.error("choose positive blocks and 1 to 10000 rounds")
    text, expected, model = proof()
    report = dict(schema="cxc.division.v1", model=model)
    if args.cxx:
        args.nm = executable(args.nm)
        args.size = executable(args.size)
        with tempfile.TemporaryDirectory(prefix="cxrt division ") as temp:
            report["target"] = target(args, Path(temp), text, expected)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    elif args.baseline:
        print(json.dumps(report))


if __name__ == "__main__":
    main()
