#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Exercise the standalone CXC compilation protocol on GNU/Linux or Windows."""

import argparse
import base64
import concurrent.futures as cf
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


def require(ok, detail):
    if not ok:
        raise AssertionError(detail)


def decode(record, field):
    encoding = record[field + "Encoding"]
    require(encoding in ("utf-8", "base64"), f"unknown {field} encoding")
    value = record[field]
    data = value.encode("utf-8") if encoding == "utf-8" else base64.b64decode(value, validate=True)
    require(len(data) == record[field + "Bytes"], f"incorrect {field} byte count")
    return data


class Suite:
    def __init__(self, opt, root):
        self.cxc = opt.cxc.resolve(strict=True)
        self.root = root
        self.env = dict(os.environ, LC_ALL="C", LANG="C", SOURCE_DATE_EPOCH="1797120000")
        for key in ("GCC_COLORS", "GCC_EXTRA_DIAGNOSTIC_OUTPUT", "GCC_URLS", "TERM_URLS"):
            self.env.pop(key, None)
        self.results = []
        self.windows = os.name == "nt" or self.cxc.suffix.lower() == ".exe"
        self.scratch = root / "compiler temp π"
        self.scratch.mkdir()
        if self.windows:
            self.env.update(TMP=str(self.scratch), TEMP=str(self.scratch))
            if os.name != "nt":  # Running the PE test via WSL interop
                names = self.env.get("WSLENV", "").split(":")
                self.env["WSLENV"] = ":".join([x for x in names if x] + ["TMP/p", "TEMP/p"])
        info = self.query(["--version", "--json"])
        self.facts = info["diagnosticFacts"]
        require(self.facts in (None, "cxc.diagnostic-facts.v1"), "unknown facts schema")
        require(info["backend"] == "gcc", "this suite needs the hosted CXC driver")
        if opt.require_facts:
            require(self.facts, "front end does not advertise diagnostic facts")
        self.native = not info.get("cross", False)
        files = {
            "plain.cpp": "int main() { return 13; }\n",
            "broken.cpp": "extern int answer(); int main() { return answer(); }\n",
            "bad.cpp": 'void publish(int); int main() { publish("input"); }\n',
            "syntax.cpp": "int f() { int value = 1 return value; }\n",
            "非法 π.cpp": "int main() { return missing; }\n",
            "invalid.cpp": '#line 7 "bad\\377.cpp"\nint a = missing;\n',
            "unsafe.cpp": "int read(int* p) { return *p; }\n",
            "args.rsp": "-fsyntax-only plain.cpp\n",
        }
        for name, text in files.items():
            (root / name).write_bytes(text.encode("utf-8"))

    def run(self, args, data=b""):
        return subprocess.run([self.cxc, *args], cwd=self.root, env=self.env,
                              input=data, capture_output=True, timeout=240)

    def query(self, args, error=False):
        p = self.run(args)
        record = json.loads(p.stdout)
        schema = "cxc.error.v1" if error else "cxc.driver.v1"
        require(record["schema"] == schema and bool(p.returncode) == error, args)
        require(not p.stderr, "unexpected output outside the query document")
        return record

    def compile(self, args, data=b"", fail=False, compare=True):
        p = self.run(["--json", *args], data)
        require(not p.stderr, f"output escaped the document {p.stderr[:200]!r}")
        require(p.stdout.count(b"\n") == 1 and p.stdout.endswith(b"\n"),
                "expected precisely one JSON line")
        record = json.loads(p.stdout)
        require(record["schema"] == "cxc.compile.v1", "incorrect schema")
        require(p.returncode == record["exitCode"], "process and protocol status disagree")
        require(record["ok"] == (not fail) and bool(p.returncode) == fail, f"unexpected result {p.stdout[:320]!r}")
        require(isinstance(record["diagnostics"], list), "missing diagnostics array")
        require(record["factsStatus"] == "captured" or not record["diagnostics"], "invented facts")
        for event in record["diagnostics"]:
            require(event["schema"] == self.facts and event["kind"] == "diagnostic", "unexpected event")
        out, err = decode(record, "stdout"), decode(record, "stderr")
        if compare:
            plain = self.run(args, data)
            require((out, err, p.returncode) == (plain.stdout, plain.stderr, plain.returncode),
                    f"ordinary invocation differed for {args!r}")
        return record, out, err

    def check(self, name, test):
        entry = dict(name=name, ok=True)
        try:
            test()
        except (AssertionError, OSError, KeyError, IndexError, TypeError, ValueError,
                subprocess.SubprocessError) as exc:
            entry.update(ok=False, error=f"{type(exc).__name__} {exc}")
            print(f"FAIL {name} {entry['error']}", flush=True)
        self.results.append(entry)

    def queries(self):
        self.query(["--help", "--json"])
        self.query(["--backend=unknown", "--print-plan", "--json"], error=True)
        for option in ("-o", "-Xlinker", "-D", "-dumpbase", "--output"):
            info = self.query(["--print-plan", "--json", option, "--json", "plain.cpp"])
            argv = info["argv"]
            require(argv[argv.index(option) + 1] == "--json", f"lost value of {option}")
        info = self.query(["--json", "--print-plan", "--", "--json"])
        require(info["argv"][info["argv"].index("--") + 1] == "--json", "lost option terminator")
        for args in ([], ["--backend=unknown"], ["--runtime=unknown"]):
            record, _, _ = self.compile(args, fail=True, compare=False)
            require(record["factsStatus"] == "driver-error" and record["error"], "missing driver error")

    def direct_exit(self, flag):
        record, out, err = self.compile([flag])
        require(out and not err and not record["diagnostics"], "lost GNU direct-exit output")
        if flag == "-dumpmachine":
            repeated, again, _ = self.compile(["--json", flag], compare=False)
            require(again == out and repeated == record, "duplicate mode switch")

    def objects(self):
        obj = "output & result.o"
        flags = ["-g", "-O0", "-frecord-gcc-switches", "-c", "plain.cpp", "-o", obj]
        p = self.run(flags)
        require(p.returncode == 0, "ordinary object compilation failed")
        previous = (self.root / obj).read_bytes()
        (self.root / obj).unlink()
        record, out, err = self.compile(flags, compare=False)
        require(out == p.stdout and err == p.stderr and (self.root / obj).read_bytes() == previous,
                "machine mode changed the object")
        require(record["factsStatus"] == ("captured" if self.facts else "unavailable"), "capability")
        self.compile(["-c", "plain.cpp", "-o", "--json"], compare=False)
        require((self.root / "--json").stat().st_size > 0, "missing --json output file")

    def executable(self):
        program = self.root / ("program.exe" if self.windows else "program")
        self.compile(["plain.cpp", "-o", program.name], compare=False)
        require(program.is_file(), "missing executable")
        result = subprocess.run([program], cwd=self.root, capture_output=True, timeout=60)
        require(result.returncode == 13, "wrong linked program")

    def link_failure(self):
        self.compile(["-c", "broken.cpp", "-o", "broken.o"], compare=False)
        record, _, err = self.compile(["broken.o", "-o", "missing.exe"], fail=True)
        require(err and not record["diagnostics"], "linker text acquired C++ semantic facts")

    def conversion(self, color):
        args = ["-fsyntax-only", "-fdiagnostics-color=" + color, "bad.cpp"]
        record, _, err = self.compile(args, fail=True)
        require(err, "empty compiler failure")
        if self.facts:
            item = record["diagnostics"][0]["facts"][0]
            require(item["actualType"] == "const char*" and item["expectedType"] == "int"
                    and item["location"]["columnUnit"] == "byte", "missing conversion context")
        else:
            require(record["factsStatus"] == "unavailable", "old front end status")

    def binary(self):
        data = b'const char s[]="\xff\x80";\n'
        record, out, _ = self.compile(["-E", "-P", "-x", "c++", "-"], data)
        require(record["stdoutEncoding"] == "base64" and b"\xff\x80" in out, "binary stdout")
        record, _, err = self.compile(["-fsyntax-only", "invalid.cpp"], fail=True)
        require(record["stderrEncoding"] == "base64" and b"bad\xff.cpp" in err, "binary stderr")

    def quoted_args(self):
        args = ["-E", "-P", "-x", "c++", '-DVALUE="a b\\"q\\\\z"', "-I", "spaces & quotes\\", "-"]
        _, out, _ = self.compile(args, b"VALUE\n")
        require(out.strip() == b'"a b\\"q\\\\z"', "lost quotes or backslashes")
        _, _, err = self.compile(["-fsyntax-only", "非法 π.cpp"], fail=True)
        require("非法 π.cpp".encode() in err, "lost non-ASCII path")

    def native_engine(self):
        for name, fail in (("plain.cpp", False), ("syntax.cpp", True)):
            args = ["--backend=native", "-fsyntax-only", name]
            record, _, _ = self.compile(args, fail=fail)
            require(record["backend"] == "native" and record["factsStatus"] == "native",
                    "native compiler facts status")

    def large(self):
        warning = b"#warning " + b"x" * 400 + b"\n"
        text = b"pass " * 100 + b"\n"
        data = (warning + text * 3) * 220
        _, out, err = self.compile(["-E", "-P", "-x", "c++", "-"], data)
        require(len(out) > 262144 and len(err) > 65536, "missing large output")

    def modes(self):
        for args, status in ((["@args.rsp"], "response-file"),
                             (["-fsyntax-only", "plain.cpp", "syntax.cpp"], "multiple-inputs"),
                             (["-x", "c", "-fsyntax-only", "plain.cpp"], "non-cxx")):
            record, _, _ = self.compile(args, fail="syntax.cpp" in args)
            require(record["factsStatus"] == (status if self.facts else "unavailable"), args)
        record, _, err = self.compile(["--strict", "-fsyntax-only", "unsafe.cpp"], fail=True)
        require(b"CX1003" in err, "missing strict failure")
        if self.facts:
            require("CX1003" in record["diagnostics"][0]["message"], "strict facts")
            path = self.root / "own report.jsonl"
            args = ["-fsyntax-only", "bad.cpp", "-fcx-diagnostic-facts=" + path.name]
            record, _, _ = self.compile(args, fail=True, compare=False)
            require(record["factsStatus"] == "external" and path.is_file(),
                    "user-selected report ownership")
            require(json.loads(path.read_bytes().splitlines()[0])["schema"] == self.facts, "external facts")
            args = ["-fdiagnostics-add-output=sarif:version=2.1,file=mine.sarif",
                    "-fsyntax-only", "bad.cpp"]
            record, _, _ = self.compile(args, fail=True, compare=False)
            require(len(record["diagnostics"]) == 2
                    and record["diagnostics"][0]["messageSource"] == "sarif"
                    and (self.root / "mine.sarif").is_file(), "duplicate or missing sink")

    def concurrent(self, jobs):
        def worker(number):
            marker = f"marker_{number:04d}".encode()
            args = ["-E", "-P", "-x", "c++", "-"]
            data = b"#warning " + marker + b"\n" + marker + b"\n"
            record, out, err = self.compile(args, data, compare=False)
            require(out.strip() == marker and marker in err, "crossed compiler streams")
            if self.facts:
                require(marker.decode() in record["diagnostics"][0]["message"], "crossed facts streams")
        with cf.ThreadPoolExecutor(max_workers=jobs) as pool:
            list(pool.map(worker, range(12)))

    def cleanup(self):
        if self.windows:
            require(not list(self.scratch.glob("cxc-json-*")), "leftover capture directory")
        elif self.facts:
            # GNU dry-run exposes its actual option values. Check only
            # the private directory belonging to this test invocation.
            record, _, err = self.compile(["-###", "-c", "plain.cpp"], compare=False)
            require(record["factsStatus"] == "not-produced", "dry run compiled a source")
            match = re.search(rb"-fcx-diagnostic-facts=([^'\"]+/facts.jsonl)", err)
            require(match and not Path(os.fsdecode(match[1])).parent.exists(), "private files still present")

    def exercise(self, jobs):
        self.check("queries and malformed driver input", self.queries)
        for flag in ("-dumpmachine", "-dumpversion", "-dumpfullversion", "-dumpspecs"):
            self.check(flag, lambda: self.direct_exit(flag))
        self.check("invalid GNU option",
                   lambda: self.compile(["--unknown-cxc-json-fixture", "plain.cpp"], fail=True))
        self.check("ordinary and JSON object bytes", self.objects)
        self.check("linked executable", self.executable)
        self.check("linker failure", self.link_failure)
        self.check("typed conversion", lambda: self.conversion("never"))
        self.check("color escape bytes", lambda: self.conversion("always"))
        self.check("binary stdout and stderr", self.binary)
        self.check("stdin and quoted paths", self.quoted_args)
        if self.native:
            self.check("native compilation", self.native_engine)
        self.check("large simultaneous streams", self.large)
        self.check("facts ownership and fallback", self.modes)
        self.check("parallel invocations", lambda: self.concurrent(jobs))
        self.check("temporary file cleanup", self.cleanup)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--json", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--require-facts", action="store_true")
    opt = parser.parse_args()
    if opt.jobs < 1:
        parser.error("--jobs must be positive")
    opt.json.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="CXC JSON ", dir=opt.json.parent) as root:
        suite = Suite(opt, Path(root).resolve())
        suite.exercise(opt.jobs)
    passed = sum(entry["ok"] for entry in suite.results)
    report = dict(schema="cxc.compile.tests.v1", diagnosticFacts=suite.facts,
                  windows=suite.windows, passed=passed, total=len(suite.results), tests=suite.results)
    opt.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{passed}/{len(suite.results)}")
    return int(passed != len(suite.results))


if __name__ == "__main__":
    raise SystemExit(main())
