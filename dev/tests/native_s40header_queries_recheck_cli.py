#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Two real ordinary actions sharing only live compiler state and their fixed invocation."""

import argparse
import hashlib
import json
from pathlib import Path
import select
import shutil
import subprocess

from native_s40_check import NativeCheck, require


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def save(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n")


class Action:
    def __init__(self, check, name, source, *, provider="", imports=(), flags=()):
        self.check = check
        self.dir = check.work / name
        self.dir.mkdir()
        self.source = source
        self.obj = self.dir / "unit.o"
        self.deps = self.dir / "dependencies.json"
        self.diag = self.dir / "diagnostics.json"
        self.report = self.dir / "module.json"
        self.receipt = self.dir / "recheck.json"
        self.module = provider
        self.bmi = self.dir / "unit.bmi" if provider else None
        self.imports = tuple(imports)
        self.argv = [*check.base, *flags, "--module-ordinary", f"--dependency-facts={self.deps}",
                     f"--diagnostic-facts={self.diag}", "-c", str(source), "-o", str(self.obj)]
        if provider:
            self.argv += [f"--module-provider={provider}", f"--module-facts={self.report}", f"--module-bmi={self.bmi}"]
        else:
            self.argv.append(f"--module-import-facts={self.report}")
        self.argv.extend(f"--module-import={a.module}={a.bmi}" for a in self.imports)

    def fresh(self, label):
        self.check.run(label, self.argv)
        self.validate()

    def private(self, identifier):
        return self.argv + [f"--module-recheck-private={identifier}", f"--module-recheck-facts={self.receipt}"]

    def files(self):
        return [self.obj, self.report, self.deps, self.diag] + ([self.bmi] if self.bmi else [])

    def validate(self):
        deps, diag, report = map(read, [self.deps, self.diag, self.report])
        blob = self.obj.read_bytes()
        require(blob[:6] == b"\x7fELF\x02\x01" and blob[16:20] == b"\x01\x00\x3e\x00", self.obj)
        for d in (deps, report):
            require(d["accepted"] and d["target"] == "linux-x64" and d["source"] == str(self.source)
                    and d["object"] == str(self.obj) and d["objectBytes"] == len(blob), self.dir)
        require(diag["source"] == str(self.source) and diag["complete"] and diag["accepted"]
                and not diag["diagnosticCount"] and deps["complete"], self.diag)
        if self.bmi:
            require(report["module"] == self.module and report["validatedBmi"] and report["bmi"] == str(self.bmi)
                    and report["bmiBytes"] == self.bmi.stat().st_size, self.report)
        paths = set()
        for item in deps["inputs"]:
            path = Path(item["path"])
            current = path.stat()
            require((current.st_dev, current.st_ino, current.st_size, sha(path)) ==
                    (item["device"], item["inode"], item["bytes"], item["sha256"]), path)
            paths.add(path)
        require({self.source, *(a.source for a in self.imports), *(a.bmi for a in self.imports)} <= paths, self.deps)

    def round(self, index, identifier):
        self.validate()
        proof = read(self.receipt)
        require(proof["schema"] == "cxc.native-ordinary-recheck.v1" and proof["round"] == index
                and proof["name"] == identifier and proof["semanticRechecked"] is True
                and proof["reusable"] is False and proof["target"] == "linux-x64"
                and proof["object"] == str(self.obj) and proof["objectSha256"] == sha(self.obj)
                and proof["objectBytes"] == self.obj.stat().st_size
                and proof["lowered"] is (not proof["objectReused"])
                and proof["generated"] is (not proof["objectReused"]), proof)
        if proof["eligible"]:
            path = Path(proof["source"])
            raw = path.read_bytes()
            a, literal = proof["offset"], proof["literal"].encode()
            b = a + len(literal)
            require(sha(path) == proof["sourceSha256"] and raw[a:b] == literal and
                    hashlib.sha256(raw[:a] + bytes(len(literal)) + raw[b:]).hexdigest() ==
                    proof["maskedSourceSha256"], proof)
        out = self.dir / f"round{index}"
        out.mkdir()
        for path in [self.receipt, *self.files()]:
            shutil.copyfile(path, out / path.name)
        return proof

    def compare(self, identifier, edit, expected, *, marker=b"2\n", failed=None):
        argv = self.check.runner + self.private(identifier)
        check = self.check
        with (self.dir / "stderr").open("wb") as err, subprocess.Popen(
            argv, cwd=check.work, env=check.env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=err
        ) as process:
            try:
                require(select.select([process.stdout], [], [], 150)[0], "baseline timeout")
                ready = process.stdout.readline()
                require(ready == b"cxc ordinary recheck ready\n", (self.dir / "stderr").read_text())
                old = self.round(1, identifier)
                require(old["objectReused"] is False, old)
                edit()
                if expected:
                    # Neither the prior ELF nor the on-disk explanation can authorize reuse.
                    self.obj.write_bytes(b"discarded")
                    self.receipt.write_text('{"reusable":true}\n')
                output, _ = process.communicate(marker, timeout=150)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
        save(self.dir / "command.json", {"argv": argv, "stdin": marker.decode(), "rc": process.returncode,
                                         "stdout": (ready + output).decode()})
        stderr = (self.dir / "stderr").read_text()
        if failed:
            require(process.returncode == 1 and failed in stderr, (failed, stderr))
            for path in (self.obj, self.receipt, self.report, self.deps):
                require(path.read_bytes() == (self.dir / "round1" / path.name).read_bytes(), path)
            return {"refused": failed}
        require(process.returncode == 0, stderr)
        new = self.round(2, identifier)
        require(new["objectReused"] is expected and old["objectSha256"] == new["baselineObjectSha256"], new)
        if expected:
            require(old["eligible"] and new["eligible"] and old["literal"] != new["literal"] and
                    old["sourceSha256"] != new["sourceSha256"] and new["reason"] == "isolated-private-literal", new)
            for field in ("source", "offset", "maskedParserSha256", "maskedSourceSha256",
                          "inputsSha256", "includeProbesSha256", "objectSha256"):
                require(old[field] == new[field], (old, new))
            if self.bmi:
                require((self.dir / "round1/unit.bmi").read_bytes() != self.bmi.read_bytes(), "stale BMI")
        # Repeat in a fresh process on identical paths. Include every byte of
        # current module metadata, current dependencies and diagnostics.
        self.fresh(self.dir.name + "-clean")
        for path in self.files():
            require(path.read_bytes() == (self.dir / "round2" / path.name).read_bytes(), path)
        return {"reason": new["reason"], "objectReused": expected, "cleanEqual": True,
                "objectChanged": old["objectSha256"] != new["objectSha256"], "bytes": new["objectBytes"]}


PRIVATE = """export module sample;
extern "C++" { namespace helpers { inline int dormant() { return VALUE; } } }
export extern "C++" { namespace api { inline int answer() {return 42;} } }
"""
CLIENT = """import sample;
int main() {return api::answer();}
"""


def example(check, label, text=PRIVATE, *, first="71", last="73", identifier="dormant", reuse=False,
            expected=None, edit_client=False, refused=None, marker=b"2\n"):
    provider = check.work / f"{label}.cppm"
    consumer = check.work / f"{label}.cpp"
    provider.write_text(text.replace("VALUE", first))
    consumer.write_text(CLIENT)
    owner = Action(check, label + "-provider", provider, provider="sample")
    owner.fresh(label + "-provider-old")
    action = Action(check, label, consumer, imports=[owner])

    def edit():
        if not marker:
            return
        provider.write_text(text.replace("VALUE", last))
        if refused:
            return
        owner.fresh(label + "-provider-new")
        if edit_client:
            consumer.write_text(CLIENT.replace("answer()", "answer()+1"))

    result = action.compare(identifier, edit, reuse, marker=marker, failed=refused)
    if expected is not None:
        check.link_and_run(label + "-current", [owner.obj, action.dir / "round2/unit.o"], expected=expected)
        check.link_and_run(label + "-reference", [owner.obj, action.obj], expected=expected)
    if label == "unused":
        for n, conflict in enumerate(("--module-query-facts=unexpected", "--native-header-batch=bad",
                                      "--module-recheck-private=duplicate", "--native-include-trace=bad")):
            q = check.run(f"conflict-{n}", action.private(identifier) + [conflict], expected=1)
            require(b"recheck" in q.stderr, q.stderr)
        check.run("alias", action.argv + [f"--module-recheck-private={identifier}",
                                         f"--module-recheck-facts={owner.bmi}"], expected=1)
        require((action.dir / "round2/unit.o").read_bytes() == action.obj.read_bytes(), "conflict replaced object")
    return result


def examples(check):
    cases = {"unused": example(check, "unused", reuse=True, expected=42)}
    altered = PRIVATE.replace("inline int dormant", "int inline other_name").replace("helpers", "internal")
    cases["other"] = example(check, "other", altered, first="12345", last="56789", identifier="other_name", reuse=True)
    reachable = PRIVATE.replace("return 42;", "return helpers::dormant();")
    cases["called"] = example(check, "called", reachable, expected=73)
    cases["constant"] = example(check, "constant", reachable.replace("inline", "constexpr"), first="41", last="42",
                                expected=42)
    cases["changed-client"] = example(check, "changed-client", edit_client=True, expected=43)
    for label in ("called", "constant", "changed-client"):
        require(cases[label]["objectChanged"], cases[label])
    for label, text in (
        ("exported", PRIVATE.replace('extern "C++"', 'export extern "C++"', 1)),
        ("unsigned", PRIVATE.replace("inline int dormant", "inline unsigned dormant")),
        ("uninstantiated", PRIVATE.replace("VALUE; }", "VALUE; } template<class T> int dormant_user(T) {return dormant();}")),
        ("changed-both", PRIVATE.replace("return 42;", "return VALUE;")),
        ("macro", PRIVATE.replace("extern", "#define NUMBER VALUE\nextern", 1).replace("return VALUE", "return NUMBER")),
    ):
        cases[label] = example(check, label, text)
    cases["width"] = example(check, "width", first="8")
    cases["unchanged"] = example(check, "unchanged", first="73")
    cases["stale"] = example(check, "stale", refused="ordinary module source differs")
    cases["interrupted"] = example(check, "interrupted", marker=b"", refused="second-round marker")
    return cases


def production(check, root, external):
    support = check.work / "support"
    # Keep project headers read-only. Compile a private copy of each primary
    # so no production file or shared BMI can be modified by this experiment.
    root = root.resolve(strict=True)
    support.mkdir()
    flags = ["-D__CX_NATIVE_SYSTEM_ABI__=1", "-fpattern-matching", "-freflection", "-fcontracts",
             "-fcontract-evaluation-semantic=enforce", "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN", f"-I{root}"]
    if external:
        flags.append(f"-I{external.resolve(strict=True)}")

    def owner(module, imports=()):
        source = support / f"{module}.cppm"
        shutil.copyfile(root / "cx" / source.name, source)
        return Action(check, module, source, provider="cx." + module, imports=imports, flags=flags)

    core = owner("core")
    core.fresh("core-baseline")
    logging = owner("logging", [core])
    logging.fresh("logging-baseline")
    regex = owner("regex", [core])
    initial = regex.source.read_bytes()
    suffix = b'\nextern "C++" { inline int cx_s40_regex_impl() { return 61; } }\n'
    regex.source.write_bytes(initial + suffix)
    regex.fresh("regex-61")
    consumer = owner("logging.filter", [logging, regex])

    def edit():
        regex.source.write_bytes(initial + suffix.replace(b"61", b"63"))
        regex.fresh("regex-63")

    result = consumer.compare("cx_s40_regex_impl", edit, True)
    require(result["bytes"] > 1024, "empty production object")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--runner")
    parser.add_argument("--cx-support", type=Path)
    parser.add_argument("--external-include", type=Path)
    parser.add_argument("--only-production", action="store_true")
    args = parser.parse_args()
    require(not args.only_production or args.cx_support, "--only-production requires --cx-support")
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    results = {} if args.only_production else examples(check)
    if args.cx_support:
        results["cx.logging.filter"] = production(check, args.cx_support, args.external_include)
    save(check.work / "summary.json", results)
    print(json.dumps(results, indent=2))


if __name__ == "__main__":
    main()
