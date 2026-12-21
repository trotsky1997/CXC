#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Observe actual C++ overload sets without changing diagnostics or objects."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

BASE = """namespace paint {
struct Pixel { friend int choose(Pixel const&) {return 15;} };
struct Brush {
   int get(int) {return 2;}
   int get(long) {return 1;}
};
}
int choose(...) {return 0;}
template<class T> int get_result(const T& t) {return choose(t);}
int decode(long) {return 1;}
int decode(int) {return 2;}
int decode(int,int) {return 3;}
int decode(paint::Pixel) {return 4;}
template<class T> int decode(T*) {return 5;}
int main() {
  paint::Brush brush;
  return decode(1) + brush.get(2) + get_result(paint::Pixel{}) == 19 ? 0 : 1;
}
"""
FAIL = """namespace missing { struct Item {}; }
int pick(char);
int pick(short);
template<class T> int need(T*);
int need(void*, void*);
struct S { int run(char); int run(short); };
int main() {
  pick(1);
  need(1);
  S s;
  s.run(1);
  missing_function(missing::Item{});
}
"""
LIBRARY = """#include <algorithm>
#include <optional>
#include <vector>
#include <memory>
int main() {
  std::vector<int> v{4,2};
  std::ranges::sort(v);
  auto p = std::make_unique<int>(3);
  std::optional<int> n{*p};
  return v.front() == 2 && *n == 3 ? 0 : 1;
}
"""


def require(ok, message):
    if not ok:
        raise RuntimeError(str(message)[:1500])


def decisions(path):
    require(path.is_file(), f"missing {path.name}")
    rows = [json.loads(line) for line in path.read_bytes().splitlines()]
    require(rows and rows[-1] == {"schema": "cxc.overload.v1", "kind": "end",
                                  "events": len(rows)-1}, ("invalid trailer", rows[-1:]))
    for i, row in enumerate(rows[:-1], 1):
        require(row["schema"] == "cxc.overload.v1" and row["event"] == i, row)
        require(row["location"]["line"] > 0 and not row["location"]["system"], row)
        if row["kind"] == "resolution":
            entries = row["candidates"]
            require(entries and sum(c["selected"] for c in entries) == (row["outcome"] == "selected"),
                    ("winner not preserved", row))
        else:
            require(row["kind"] == "lookup" and isinstance(row["searched"], list), row)
    return rows[:-1]


def calls(events, name):
    return [r for r in events if r["kind"] == "resolution"
            and any(c.get("name") == name for c in r["candidates"])]


def check_success(rows):
    records = calls(rows, "decode")
    require(len(records) == 1, records)
    items = records[0]["candidates"]
    selected, = [c for c in items if c["selected"]]
    require(selected["declaration"]["line"] == 11 and selected["signature"] == "int decode(int)", items)
    require(selected["conversions"][0]["rank"] == "identity", selected)
    losing, = [c for c in items if c["declaration"]["line"] == 10]
    require(losing["viability"] == "viable" and losing["conversions"][0]["rank"] == "standard", losing)
    require({c.get("reason") for c in items} >= {"arity", "conversion"}, items)
    require(any(c["selected"] and c["declaration"]["line"] == 4
                for c in calls(rows, "get")[0]["candidates"]), "member winner")
    require(any(r["instantiations"] and any(c["selected"] and c["declaration"]["line"] == 2
                                           for c in r["candidates"])
                for r in calls(rows, "choose")), "instantiation or hidden friend missing")
    lookups = [r for r in rows if r.get("name") == "choose"]
    require(any(len(r["ordinary"]) == 1 and len(r["combined"]) == 2
                and any(s["name"] == "paint" for s in r["searched"]) for r in lookups), lookups)


def check_failure(rows):
    for name in ("pick", "run"):
        require(calls(rows, name)[0]["outcome"] == "ambiguous", name)
    record, = calls(rows, "need")
    require(record["outcome"] == "no-viable-candidate", record)
    require({c.get("reason") for c in record["candidates"]} ==
            {"arity", "template-unification"}, record)
    lookup, = [r for r in rows if r.get("name") == "missing_function"]
    require(lookup["ordinary"] == lookup["combined"] == []
            and any(s["name"] == "missing" for s in lookup["searched"]), lookup)


def check(args, root):
    summary = []
    commands = 0
    env = dict(os.environ, SOURCE_DATE_EPOCH="1797120000", LC_ALL="C", GCC_COLORS="")
    input_file = root/"source file.cpp"
    output = root/("probe.obj" if os.name == "nt" else "probe.o")
    record = root/"overload decisions.jsonl"
    facts = root/"diagnostic facts.jsonl"

    def run(*flags, fail=False):
        nonlocal commands
        commands += 1
        p = subprocess.run([args.cxc, *flags], cwd=root, env=env, capture_output=True, timeout=360)
        require((p.returncode == 0) != fail, (flags, p.returncode, p.stderr[-720:]))
        return p

    for standard in ("c++23", "c++29"):
        for case, source in (("ranking", BASE), ("failure", FAIL), ("library", LIBRARY),
                             ("none", "int n = 42;\n")):
            input_file.write_text(source, encoding="utf-8", newline="\n")
            flags = ["-std="+standard, "-O2", "-frandom-seed=cxc-report", "-c", input_file.name,
                     "-o", output.name, "-fcx-diagnostic-facts="+str(facts)]
            bad = case == "failure"
            a = run(*flags, fail=bad)
            code = None if bad else output.read_bytes()
            side = facts.read_bytes()
            if not bad:
                output.unlink()
            facts.unlink()
            record.write_text("stale record\n", encoding="utf-8")
            b = run(*flags, "-fcx-overload-report="+str(record), fail=bad)
            require((a.returncode, a.stdout, a.stderr) == (b.returncode, b.stdout, b.stderr),
                    ("diagnostic drift", a.stderr[:400], b.stderr[:400]))
            require(side == facts.read_bytes(), "typed diagnostic drift")
            require(bad or output.read_bytes() == code, "object drift")
            rows = decisions(record)
            if case == "ranking":
                check_success(rows)
            elif bad:
                check_failure(rows)
            elif case == "none":
                require(not rows, rows)
            else:
                require(any(r["kind"] == "resolution" for r in rows), "empty library test")
            summary.append(dict(standard=standard, test=case, events=len(rows), status=b.returncode,
                                objectSha256=hashlib.sha256(code).hexdigest() if code else None,
                                diagnosticsBytes=len(side)))
            print(standard, case, len(rows), "observations", flush=True)
    input_file.write_text("int n;\n", encoding="utf-8")
    run("-fsyntax-only", input_file.name, "-fcx-overload-report="+str(root/"missing"/"out"), fail=True)
    run("-fsyntax-only", input_file.name, "-fcx-diagnostic-facts="+str(facts),
        "-fcx-overload-report="+str(facts), fail=True)
    return {"format":"cxc.overload-checks/1", "platform":os.name, "commands":commands, "runs":summary}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    args.cxc = args.cxc.resolve(strict=True)
    args.work.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.work, prefix="cxc choices ") as td:
        result = check(args, Path(td).resolve())
    if args.json:
        args.json.write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    print("Passed", result["commands"], "calls")


if __name__ == "__main__":
    main()
