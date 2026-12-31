#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Run additional ordinary Linux Native product tests against the installed S40 N2 driver."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

from native_s40_check import ROOT, require


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def installed_driver(path):
    # Bind the extra tests to the recorded products. The joint bootstrap
    # verifier separately examines their physical source and action closure.
    receipt = json.loads(path.read_bytes())
    require((receipt["schema"], receipt["stage"], receipt["status"], receipt["safety"]) ==
            ("cxc.native-self-bootstrap.v2", "S40", "accepted", "ordinary-native") and
            receipt["sdkComponent"] == "freestanding-runtime" and receipt["blockedAt"] is None,
            "need an accepted ordinary S40 two-generation receipt")
    names = [row["id"] for row in receipt["sourceInventory"]]
    require(len(names) == len(set(names)) == receipt["sourceCount"] > 0, "invalid source inventory")
    producer = receipt["seedCompiler"]
    products = []
    for label in ("generation1", "generation2"):
        generation = receipt[label]
        driver = Path(generation["installedDriver"]).resolve(strict=True)
        require(generation["producer"] == producer and generation["stage"] == "S40" and
                generation["attempted"] == generation["accepted"] == len(names) and
                generation["notAttempted"] == 0 and
                [row["id"] for row in generation["actions"]] == names and
                all(row["accepted"] and row["argv"][0] == producer for row in generation["actions"]),
                f"incomplete {label} or wrong producer")
        require(all(generation[key]["accepted"] for key in ("install", "test", "link", "productTests")) and
                generation["link"]["proof"]["linker"] == "cxclinker" and
                driver == path.parent / label / "sdk/bin/cxc" and
                generation["binarySha256"] == digest(generation["binary"]) == digest(driver),
                f"driver differs from tested {label}")
        producer = str(driver)
        products.append({key: generation[key] for key in
                         ("producer", "accepted", "binary", "installedDriver", "binarySha256", "productTests")})
    return driver, products


FACTS = {
    ".deps.json": ("cxc.native-tu-dependencies.v1", "inputs"),
    ".proof.json": ("cxc.native-link-facts.v1", "proof"),
    ".diag.json": ("cxc.native-diagnostic-facts.v1", "diagnosticCount"),
    ".diagnostics.json": ("cxc.native-diagnostic-facts.v1", "diagnosticCount"),
    ".module.json": ("cxc.native-ordinary-module.v1", "module"),
}
CONTRACT_RUNS = {f"violation-{n}-run.json" for n in range(1, 5)}


def read_record(path):
    def unique_fields(pairs):
        fields = dict(pairs)
        require(len(fields) == len(pairs), f"duplicate JSON key: {path}")
        return fields

    record = json.loads(path.read_bytes(), object_pairs_hook=unique_fields)
    require(isinstance(record, dict), f"expected JSON object: {path}")
    return record


def record_kind(path, record):
    # A sidecar has both a reserved filename and a typed payload. Never let
    # action keys hide it from the subsequent input, image or diagnostic checks.
    markers = {marker for _, marker in FACTS.values()} & record.keys()
    for suffix, (schema, marker) in FACTS.items():
        if path.name.endswith(suffix):
            require(record.get("schema") == schema and markers == {marker} and
                    not {"argv", "rc"}.intersection(record), f"invalid or ambiguous {suffix} facts: {path}")
            return marker
    require(not markers and "schema" not in record, f"misnamed facts: {path}")
    if path.name == "comparison.json":
        # The two differential suites also write a map of comparison results.
        require(record and not {"argv", "rc"}.intersection(record) and
                all(isinstance(item, dict) for item in record.values()), f"invalid comparison: {path}")
        return "comparison"

    require(type(record.get("rc")) is int, f"invalid action exit code: {path}")
    if path.parts[-3:-1] == ("function_contracts", "26") and path.name in CONTRACT_RUNS:
        # The contract signal runner records just the exit status and stderr.
        require(record.keys() == {"rc", "stderr"} and isinstance(record["stderr"], str),
                f"invalid contract action: {path}")
    else:
        argv = record.get("argv")
        require(isinstance(argv, list) and argv and all(isinstance(arg, str) for arg in argv) and argv[0],
                f"invalid action argv: {path}")
        if path.name.endswith("-host.json"):
            require(record.keys() == {"argv", "rc", "runner"} and isinstance(record["runner"], list) and
                    all(isinstance(arg, str) for arg in record["runner"]), f"invalid host action: {path}")
        else:
            require(record.keys() == {"argv", "rc", "stdout", "stderr"} and
                    isinstance(record["stdout"], str) and isinstance(record["stderr"], str),
                    f"invalid action: {path}")
    return "action"


def collect(folder):
    # The individual tests verify dependencies, diagnostics and linked images.
    # Index their exact action logs and sidecars in one machine-readable file.
    logs, objects, images, diagnostics = [], [], [], []
    for path in sorted(folder.rglob("*.json")):
        record = read_record(path)
        kind = record_kind(path, record)
        if kind == "action":
            logs.append({"result": str(path), "sha256": digest(path),
                         "argv": record.get("argv"), "exitCode": record["rc"]})
        elif kind == "inputs":
            objects.append({"source": record["source"], "object": record["object"],
                            "inputs": str(path), "bytes": record["objectBytes"], "sha256": digest(record["object"])})
        elif kind == "proof":
            image = path.with_name(path.name.removesuffix(".proof.json") + ".app")
            require(image.stat().st_size == record["proof"]["executableBytes"], f"image changed: {image}")
            images.append({"path": str(image), "linkFacts": str(path), "bytes": image.stat().st_size,
                           "sha256": digest(image)})
        elif kind == "diagnosticCount":
            diagnostics.append({"facts": str(path), "accepted": record["accepted"], "source": record["source"]})
    return {"actions": logs, "compiled": objects, "diagnostics": diagnostics, "images": images}


EXPECTED_IMAGES = {
    "constructor_shared_returns": 4, "nested_initializer_lists": 12, "cx_modules": 1,
    "product_containers": 2, "assignment_order": 9, "mapping_emplace": 2,
    "string_floating": 9, "type_reflection": 4, "function_contracts": 14, "pattern_matching": 2,
}


def verify_products(report, cxc_path):
    path = Path(cxc_path).resolve(strict=True)
    driver, generations = installed_driver(path)
    sysroot = driver.parent.parent / "sysroot"
    require(report["schema"] == "cxc.s40-n2-products.v1" and report["receipt"] == str(path) and
            report["driver"] == str(driver) and report["generations"] == generations and report["accepted"] and
            (report["stage"], report["safety"], report["target"], report["device"]) ==
            ("S40", "ordinary-native", "linux-x64", "cpu"), "N2 product identity differs")
    require([row["name"] for row in report["tests"]] == list(EXPECTED_IMAGES), "missing N2 suite")
    for row in report["tests"]:
        folder = Path(row["directory"])
        script = Path(row["script"])
        name = row["name"]
        require(folder.name == name and script.name == f"native_s40_{name}_cli.py" and
                script.read_bytes() == (ROOT / "dev/tests" / script.name).read_bytes() and
                row["argv"][1:7] == ["-B", str(script), "--compiler", str(driver), "--directory", str(folder)] and
                row["exitCode"] == 0 and row["stdoutSha256"] == digest(row["stdout"]) and
                row["stderrSha256"] == digest(row["stderr"]), f"invalid {name} invocation")
        for key, entries in collect(folder).items():
            require(row[key] == entries, f"changed {name} {key}")
        require(len(row["images"]) == EXPECTED_IMAGES[name] and row["compiled"], f"missing {name} image")
        for unit in row["compiled"]:
            dep = json.loads(Path(unit["inputs"]).read_bytes())
            require(dep["accepted"] and dep["complete"] and dep["safety"] == "ordinary-native" and
                    dep["target"] == "linux-x64" and Path(unit["object"]).stat().st_size == unit["bytes"] and
                    any(item["path"] == unit["source"] for item in dep["inputs"]), f"wrong {name} input facts")
            for item in dep["inputs"]:
                p = Path(item["path"])
                st = p.stat()
                require((st.st_dev, st.st_ino, st.st_size, digest(p)) ==
                        (item["device"], item["inode"], item["bytes"], item["sha256"]), f"changed input {p}")
        for entry in row["images"]:
            image = Path(entry["path"])
            proof = json.loads(Path(entry["linkFacts"]).read_bytes())["proof"]
            require(proof["linker"] == "cxclinker" and proof["accepted"] and proof["validatedInputs"] and
                    proof["validatedImage"] and proof["sdkSysroot"] == str(sysroot) and
                    image.read_bytes()[:6] == bytes.fromhex("7f454c460201"), f"wrong target {image}")
            link = json.loads(image.with_name(image.stem + "-link.json").read_bytes())
            run = json.loads(image.with_name(image.stem + "-run.json").read_bytes())
            require(str(driver) in link["argv"] and link["argv"][-2:] == ["-o", str(image)] and
                    "--linker=cxclinker" in link["argv"] and link["rc"] == 0, f"different link for {image}")
            if image.stem.startswith("violation-"):
                sig = 6 if image.stem == "violation-4" else 4
                require(run["rc"] in (-sig, 128 + sig), f"unexpected contract violation {image}")
            else:
                code = 0 if image.stem in ("cx-core", "catalog", "probe-o", "probe-obj") else 42
                require(str(image) in run["argv"] and run["rc"] == code, f"different test result for {image}")
    return True


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--receipt", type=Path, required=True)
    p.add_argument("--directory", type=Path, required=True)
    p.add_argument("--cx-root", type=Path, required=True)
    p.add_argument("--runner", type=Path, help="optional Linux runner that propagates child signal status")
    p.add_argument("--host-cxx", default="g++", help="C++23 reference compiler producing local executables")
    args = p.parse_args()
    path = args.receipt.resolve(strict=True)
    driver, generations = installed_driver(path)
    work = args.directory.resolve()
    work.mkdir(parents=True)
    cx = args.cx_root.resolve(strict=True)
    host = ["--host-cxx", args.host_cxx]
    suites = (
        ("constructor_shared_returns", []), ("nested_initializer_lists", host),
        ("cx_modules", ["--cx-root", cx]), ("product_containers", ["--installed", "--cx-root", cx]),
        ("assignment_order", host), ("mapping_emplace", host), ("string_floating", host),
        ("type_reflection", []), ("function_contracts", []), ("pattern_matching", []),
    )
    result = {"schema": "cxc.s40-n2-products.v1", "stage": "S40", "safety": "ordinary-native",
              "target": "linux-x64", "device": "cpu", "receipt": str(path), "generations": generations,
              "driver": str(driver), "cxRoot": str(cx), "tests": [], "accepted": False}
    summary = work / "products.json"
    for name, extra in suites:
        case = work / name
        script = ROOT / "dev/tests" / ("native_s40_" + name + "_cli.py")
        argv = [sys.executable, "-B", script, "--compiler", driver, "--directory", case, *extra]
        if args.runner:
            argv.extend(["--runner", args.runner.resolve(strict=True)])
        before = time.monotonic_ns()
        stdout, stderr = work / (name + ".stdout"), work / (name + ".stderr")
        with stdout.open("wb") as out, stderr.open("wb") as err:
            run = subprocess.run(argv, stdout=out, stderr=err, timeout=1200)
        row = {"name": name, "script": str(script), "argv": list(map(str, argv)),
               "exitCode": run.returncode, "elapsedNs": time.monotonic_ns() - before,
               "stdout": str(stdout), "stderr": str(stderr), "directory": str(case),
               "stdoutSha256": digest(stdout), "stderrSha256": digest(stderr)}
        result["tests"].append(row)
        if run.returncode == 0:
            row.update(collect(case))
            require(row["images"], f"{name} did not link a target")
        summary.write_text(json.dumps(result, indent=2) + "\n")
        print(name, run.returncode, str(stdout), str(stderr), flush=True)
    if all(case["exitCode"] == 0 for case in result["tests"]):
        verify_products(dict(result, accepted=True), path)
        result["accepted"] = True
        summary.write_text(json.dumps(result, indent=2) + "\n")
    return int(not result["accepted"])


if __name__ == "__main__":
    sys.exit(main())
