#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Compare CXC with and without the optional C++ diagnostic facts stream."""

import argparse
import concurrent.futures as cf
from dataclasses import dataclass
import json
import os
from pathlib import Path
import runpy
import subprocess
import tempfile


@dataclass(frozen=True)
class Case:
    name: str
    source: str
    flags: tuple = ()
    file: str = "fixture.cpp"
    origin: str = "fixture"


ARGS = 'void publish(int count);\nvoid f() {\n    publish("hello");\n}\n'
JOBS = """#include <vector>
#include <memory>
struct Job { int priority; };
int main() {
    std::vector<std::unique_ptr<Job>> jobs;
    auto job = std::make_unique<Job>(4);
    jobs.push_back(job);
    return job->priority;
}
"""
CONCEPT = """#include <concepts>
template<std::integral T> int steps(T n) { return n; }
int main() { return steps(2.5); }
"""
NESTED = """template<class T> void inner(T x) { x.no_method(); }
template<class T> void wrapper(T t) { inner(t); }
template<class T> void outer(T t) { wrapper(t); }
int main() { outer(3); }
"""
UNUSED = "int f() { int n; return 0; }\n"
WARN = ("-Wunused-variable",)
ERROR = ("-Werror=unused-variable",)
CLEAN = {"clean", "suppressed", "pragma", "substitution", "moved"}


def fixtures():
    return [
        Case("clean", "int main() { return 0; }\n"),
        Case("suppressed", UNUSED, (*WARN, "-w")),
        Case("pragma", '#pragma GCC diagnostic ignored "-Wunused-variable"\n' + UNUSED, ERROR),
        Case("substitution", "template<class T> auto f(T x) -> decltype(x.foo());\n"
             "void f(...); void g() { f(3); }\n"),
        Case("warning", UNUSED, WARN),
        Case("promoted", UNUSED, ERROR),
        Case("hidden-option", UNUSED, (*WARN, "-fno-diagnostics-show-option")),
        Case("limited", "int a = no_a;\nint b = no_b;\n", ("-fmax-errors=1",)),
        Case("missing", '#include "cxc-no-such-fixture-header.h"\n'),
        Case("syntax", "int f() { auto n = 9 return n; }\n"),
        Case("conversion", ARGS),
        Case("color", ARGS, ("-fdiagnostics-color=always",)),
        Case("permissive", ARGS, ("-fpermissive",)),
        Case("combined", ARGS, ("-fdiagnostics-add-output=sarif",)),
        Case("sarif", ARGS, ("-fdiagnostics-set-output=sarif",)),
        Case("return", "struct S {}; int f() { return S{}; }\n"),
        Case("initialization", "struct S {}; int x = S{};\n"),
        Case("macro", 'void publish(int);\n#define SEND() publish("bad")\nvoid f() { SEND(); }\n'),
        Case("unicode", "int f() {\n\tint 条数 = 5; return 条輸;\n}\n", file="非ASCII π.cpp"),
        Case("invalid-utf8", '#line 7 "bad\\377.cpp"\nint a = no_a;\n'),
        Case("deleted-copy", "struct S { S(const S&) = delete; }; S f(S& a) { return a; }\n"),
        Case("deleted-assignment",
             "struct S { S& operator=(const S&) = delete; }; void f(S& a) { a = a; }\n"),
        Case("deleted-move",
             "struct S { S(S&&) = delete; }; S f(S&& a) { return static_cast<S&&>(a); }\n"),
        Case("deleted-free", "void destroy(int) = delete; void f() { destroy(1); }\n"),
        Case("nested", NESTED, ("-ftemplate-backtrace-limit=1",)),
        Case("concept", CONCEPT),
        Case("shallow", CONCEPT, ("-fconcepts-diagnostics-depth=0",)),
        Case("requirement", "template<class T> concept Has = requires(T x) { x.foo(); };\n"
             "template<Has T> void f(T); void g() { f(1); }\n"),
        Case("jobs", JOBS),
        Case("jobs-sarif", JOBS, ("-fdiagnostics-set-output=sarif",)),
        Case("const-jobs", JOBS.replace("auto job", "const auto job")),
        Case("expression-jobs", JOBS.replace("jobs.push_back(job)",
                                            "auto ptr = &job; jobs.push_back(*ptr)")),
        Case("moved", JOBS.replace("jobs.push_back(job)", "jobs.push_back(std::move(job))")
             .replace("return job->priority", "return 0")),
        Case("strict", "int read(int *p) { return *p; }\n",
             ("--strict", "-fcx-safety-report=safety.jsonl")),
    ]


def require(test, reason):
    if not test:
        raise AssertionError(reason)


def point(obj):
    if obj is not None:
        require(isinstance(obj["file"], str) and obj["line"] > 0 and obj["column"] >= 0
                and obj["columnUnit"] == "byte" and isinstance(obj["system"], bool),
                "invalid location")


def verify_stream(rows):
    last = 0
    for ordinal, row in enumerate(rows, 1):
        require(row["schema"] == "cxc.diagnostic-facts.v1" and row["kind"] == "diagnostic",
                "unknown event schema")
        require(row["ordinal"] == ordinal and row["groupIndex"] in (1, last + 1), "ordering")
        last = row["groupIndex"]
        require(row["severity"] in ("warning", "note", "error", "fatal"), "severity")
        point(row["location"])
        if row["location"]:
            point(row["start"])
            point(row["end"])
            require(row["endInclusive"] is True, "range convention")
        if "message" in row:
            require(row["message"] and row["messageSource"] in ("text", "sarif"), "message")
        for item in row["facts"] + row["instantiations"]:
            point(item["location"])
            point(item.get("declaration"))
            for a in item.get("arguments", []):
                point(a["location"])
                point(a.get("declaration"))
            if "parameters" in item:
                require(len(item["parameters"]) == len(item["parameterFacts"]), "parameter order")
            if "kind" in item:
                require(item["kind"] in ("conversion", "constraint", "deleted-copy",
                                         "deleted-function"), "fact type")


def verify_case(case, rows, result, directory):
    name = case.name
    if name in CLEAN:
        require(result.returncode == 0 and not rows, "unexpected diagnostic")
        return
    warning = name in ("warning", "hidden-option", "permissive")
    require(rows and ((result.returncode == 0) == warning), "unexpected outcome")
    first = rows[0]
    level = "warning" if warning else "fatal" if name == "missing" else "error"
    require(first["severity"] == level, "effective severity")
    source = "sarif" if name in ("sarif", "combined", "jobs-sarif") else "text"
    require(first["messageSource"] == source, "wrong rendered message source")
    if source == "sarif":
        sarif = json.loads(next(directory.glob("*.sarif")).read_bytes())
        message = sarif["runs"][0]["results"][0]["message"]["text"]
        require(first["message"] == message, "rendered SARIF message differs")
    elif name != "invalid-utf8":
        require(first["message"].encode("utf-8") in result.stderr, "rendered text differs")
    facts = [item for row in rows for item in row["facts"]]
    if name in ("warning", "hidden-option", "promoted"):
        option = ERROR[0] if name == "promoted" else WARN[0]
        require(len(rows) == 1 and first["option"] == option and first["optionId"] > 0,
                "missing or incorrect GCC option")
    elif name == "limited":
        require(len(rows) == 1 and first["location"]["line"] == 1, "suppressed error leaked")
    elif case.source == ARGS:
        require(len(rows) == 2 and len(facts) == 1, "duplicate diagnostics or typed operands")
        item = facts[0]
        require(item["kind"] == "conversion" and item["name"] == "publish"
                and item["actualType"] == "const char*" and item["expectedType"] == "int"
                and item["declaration"]["line"] == 1, "argument mismatch")
        require(first["option"] == "-fpermissive" and first["start"]["column"] == 13
                and first["end"]["column"] == 19, "incorrect span or option")
    elif name in ("return", "initialization"):
        require(facts[0]["actualType"] == "S" and facts[0]["expectedType"] == "int",
                "conversion types")
    elif name == "macro":
        require(first["location"]["line"] == 3 and first["location"]["column"] == 12,
                "expected expansion site")
    elif name == "unicode":
        loc = first["location"]
        require(loc["file"].endswith(case.file) and loc["column"] == 25
                and first["end"]["column"] == 30, "non-ASCII byte columns")
    elif name == "invalid-utf8":
        require(first["location"]["line"] == 7, "invalid host bytes damaged the record")
    elif name.startswith("deleted-"):
        item = facts[0]
        copy = name in ("deleted-copy", "deleted-assignment")
        require(item["kind"] == ("deleted-copy" if copy else "deleted-function")
                and item["constructor"] == (name in ("deleted-copy", "deleted-move"))
                and item["assignment"] == (name == "deleted-assignment")
                and item["declaration"]["line"] == 1, "deleted overload")
    elif name == "nested":
        frames = first["instantiations"]
        require([e["name"] for e in frames] == ["inner", "wrapper", "outer"]
                and [e["location"]["line"] for e in frames] == [2, 3, 4],
                "backtrace display limit affected compiler facts")
    elif name == "concept":
        atom = next(i for i in facts if i.get("evaluatedTo") is False)
        require(atom["kind"] == "constraint" and atom["templateTypes"][0]["type"] == "double"
                and atom["concepts"][0]["name"] == "integral" and atom["expression"],
                "failed concept binding")
    elif name == "shallow":
        require(facts and all("evaluatedTo" not in f for f in facts), "invented hidden atom")
    elif name == "requirement":
        require(any(f.get("invalidRequirement") and "foo" in f["expression"] for f in facts),
                "missing invalid requirement")
    elif "jobs" in name:
        frame = next(f for f in first["instantiations"] if f.get("name") == "push_back")
        loc = frame["location"]
        arg = frame["arguments"][0]
        param = frame["parameterFacts"][0]
        require(first["location"]["system"] and not loc["system"] and loc["line"] == 7,
                "instantiation request is not the user call")
        require(param["binding"] == "const&" and "unique_ptr<Job>" in frame["parameters"][0]
                and param["deletedCopy"]["declaration"]["system"], "selected overload")
        if name == "expression-jobs":
            require("name" not in arg, "invented a variable name for a compound expression")
        else:
            require(loc["column"] == 19 and arg["location"]["column"] == 20
                    and arg["name"] == "job" and arg["declaration"]["line"] == 6
                    and arg["const"] == (name == "const-jobs"), "argument attribution")
    elif name == "strict":
        require("CX1003" in first["message"], "strict diagnostic missing")


def invoke(cli, directory):
    env = dict(os.environ, LC_ALL="C", LANG="C", SOURCE_DATE_EPOCH="1797120000")
    for key in ("GCC_COLORS", "GCC_EXTRA_DIAGNOSTIC_OUTPUT", "GCC_URLS", "TERM_URLS"):
        env.pop(key, None)
    result = subprocess.run(cli, cwd=directory, env=env, capture_output=True, timeout=240)
    require(result.returncode >= 0 and b"internal compiler error" not in result.stderr.lower(),
            "compiler failure")
    return result


def evaluate(task, opt, tmp):
    i, case = task
    entry = dict(name=case.name, origin=case.origin, ok=False)
    directory = tmp / str(i)
    directory.mkdir()
    try:
        (directory / case.file).write_bytes(case.source.encode("utf-8"))
        cli = [opt.cxc, f"-std=c++{opt.cpp}", "-fdiagnostics-color=never", "-fsyntax-only",
               *case.flags, case.file]
        facts = directory / "diagnostics with spaces.jsonl"
        safety = directory / "safety.jsonl"
        plain = invoke(cli, directory)
        entry["rc"] = plain.returncode
        require(not facts.exists(), "unexpected side file")
        old = safety.read_bytes() if safety.exists() else None
        safety.unlink(missing_ok=True)
        for path in directory.glob("*.sarif"):
            path.unlink()
        enabled = invoke([*cli, "-fcx-diagnostic-facts=" + facts.name], directory)
        require((plain.returncode, plain.stdout, plain.stderr)
                == (enabled.returncode, enabled.stdout, enabled.stderr), "terminal output changed")
        require(old == (safety.read_bytes() if safety.exists() else None), "safety report changed")
        if case.origin == "driver":
            require(enabled.returncode != 0 and not facts.exists(), "expected driver rejection")
        else:
            raw = facts.read_bytes()
            require(not raw or raw.endswith(b"\n"), "partial JSONL")
            rows = [json.loads(line) for line in raw.splitlines()]
            verify_stream(rows)
            entry.update(events=len(rows), facts=sum(len(row["facts"]) for row in rows))
            if case.origin == "fixture":
                verify_case(case, rows, enabled, directory)
            elif enabled.returncode:
                require(any(row["severity"] in ("error", "fatal") for row in rows),
                        "no error recorded")
        entry["ok"] = True
    except (AssertionError, OSError, KeyError, IndexError, TypeError, StopIteration,
            ValueError, subprocess.SubprocessError) as e:
        entry["error"] = f"{type(e).__name__} {e}"
        print("FAIL", case.name, entry["error"], flush=True)
    return entry


def object_matrix(opt, directory):
    """The paths of diagnostic artifacts must not enter debug data or switch records."""
    (directory / "unit.cpp").write_text("int f(int n) { return n + 1; }\n", encoding="utf-8")
    tests = []
    for mode, flags in (("debug", ["-g"]), ("switches", ["-frecord-gcc-switches"]),
                        ("both", ["-g", "-frecord-gcc-switches"]),
                        ("lto", ["-g", "-frecord-gcc-switches", "-flto", "-frandom-seed=42"])):
        entry = dict(name=mode, origin="objects", ok=False)
        baseline = None
        try:
            for i, (facts, sarif) in enumerate(((False, False), (True, False),
                                                (False, True), (True, True))):
                label = f"{mode}-{i}"
                obj = directory / "unit.o"
                obj.unlink(missing_ok=True)
                cli = [opt.cxc, f"-std=c++{opt.cpp}", "-O0", "-fno-inline", *flags]
                if facts:
                    cli.append("-fcx-diagnostic-facts=" + label + ".jsonl")
                if sarif:
                    cli.append("-fdiagnostics-add-output=sarif:version=2.1,file=" + label + ".sarif")
                result = invoke([*cli, "-c", "unit.cpp", "-o", obj.name], directory)
                require(result.returncode == 0, result.stderr.decode("utf-8", "replace")[:300])
                if facts:
                    raw = (directory / (label + ".jsonl")).read_bytes()
                    rows = [json.loads(line) for line in raw.splitlines()]
                    verify_stream(rows)
                    # PE targets can issue a real note for this ELF-only option.
                    require(all(row["severity"] == "note" and "-frecord-gcc-switches" in flags
                                and "-frecord-gcc-switches" in row.get("message", "") for row in rows),
                            "unexpected diagnostic while compiling the object")
                if sarif:
                    require(json.loads((directory / (label + ".sarif")).read_bytes())["runs"],
                            "missing SARIF")
                data = obj.read_bytes()
                if baseline is None:
                    baseline = data
                    if "-frecord-gcc-switches" in flags and b"-frecord-gcc-switches" not in result.stderr:
                        require(b"-fno-inline" in data, "unrelated switch not recorded")
                require(data == baseline, f"{label} changed the object")
            entry.update(ok=True, objects=4)
        except (AssertionError, OSError, KeyError, ValueError, subprocess.SubprocessError) as e:
            entry["error"] = str(e)
            print("FAIL", mode, e, flush=True)
        tests.append(entry)
    result = invoke([opt.cxc, "-fsyntax-only", "unit.cpp",
                     "-fcx-diagnostic-facts=missing/directory.jsonl"], directory)
    tests.append(dict(name="unwritable", origin="io", ok=result.returncode != 0
                      and b"cannot open CXC diagnostic facts" in result.stderr))
    return tests


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", type=Path, required=True)
    parser.add_argument("--json", type=Path, required=True)
    parser.add_argument("--cpp", type=int, choices=(23, 26, 29), default=23)
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--cases", type=Path, help="additional *.cpp argument-free fixtures")
    parser.add_argument("--safety-corpus", action="store_true",
                        help="also compare the existing safety.py corpus in syntax-only mode")
    opt = parser.parse_args()
    opt.cxc = opt.cxc.resolve(strict=True)
    if opt.jobs < 1:
        parser.error("--jobs must be positive")
    cases = fixtures()
    if opt.cases:
        extra = sorted(opt.cases.resolve(strict=True).glob("*.cpp"))
        if not extra:
            parser.error("no C++ fixtures in --cases directory")
        for path in extra:
            cases.append(Case(path.name, path.read_text(encoding="utf-8"),
                              ("-iquote", str(path.parent)), path.name, "external"))
    if opt.safety_corpus:
        corpus = runpy.run_path(str(Path(__file__).with_name("safety.py")))["cases"]
        for name, wanted, body, flags, _ in corpus:
            if name == "generated unreachable" and opt.cpp != 29:
                continue
            cli = list(flags)
            if "--verified" not in cli:
                cli.append("--strict")
            cli.append("-fcx-safety-report=safety.jsonl")
            cases.append(Case(name, body + "\n", tuple(cli),
                              origin="driver" if wanted == "--flag" else "safety"))
    opt.json.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=opt.json.parent, prefix="CXC facts ") as td:
        tmp = Path(td).resolve()
        with cf.ThreadPoolExecutor(max_workers=opt.jobs) as pool:
            tests = list(pool.map(lambda x: evaluate(x, opt, tmp), enumerate(cases)))
        tests.extend(object_matrix(opt, tmp))
    passed = sum(entry["ok"] for entry in tests)
    report = dict(schema="cxc.diagnostic-facts.tests.v1", cpp=opt.cpp,
                  total=len(tests), passed=passed, tests=tests)
    opt.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{passed}/{len(tests)}")
    return int(passed != len(tests))


if __name__ == "__main__":
    raise SystemExit(main())
