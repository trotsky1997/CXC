#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Reconcile production actions against released CXC sources. Never certifies a generation."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import subprocess

import native_self_bootstrap as b


# Full release commits and original, unmodified *ordinary* receipts.
RELEASES = (
    ("S40", "c895a21da80b17ca878fa70f14c61d741033da08",
     "0390b93146faf3f165ff0d6c4434038cd350778557c39fe2af742c6302aa4a24", 719),
    ("S40blood", "7b0052b65bd61f020931121f8dbfd09adc78c64f",
     "ab462ce636caada85e35fd64d032ed2048c21edef1225cbb44486ef3e412ea93", 722),
    ("S40header", "59cdd50d7f6994fee4d0f7a43755458490051732",
     "a021adcfc7377f409518ab2f237be1bb5a2ef974a7d9b0f3dadab39e51e01d9e", 723),
)


def require(value, reason):
    if not value:
        raise ValueError(reason)


def git(root, *args, data=None):
    return subprocess.check_output(["git", "-C", root, *args], input=data)


def clean_row(row):
    key = row["id"]
    require(b.safe_source_id(key) and row["relative"] == b.source_relative(key)
            and row["flags"] == b.source_flags(key), "unexpected source or flags for " + key)
    return {k: row[k] for k in ("id", "relative", "sourceBytes", "sha256", "flags")}


def verify_blobs(root, rev, rows, *, recover=False):
    """Use the actual published blob bytes, including their original line endings."""
    query = "".join(rev + ":" + r["relative"] + "\n" for r in rows)
    data = git(root, "cat-file", "--batch", data=query.encode("ascii"))
    cursor = 0
    for row in rows:
        end = data.index(b"\n", cursor)
        header = data[cursor:end].split()
        require(len(header) == 3 and header[1] == b"blob", "missing source " + row["id"])
        size = int(header[2])
        cursor = end + 1
        if recover:
            row.update(sourceBytes=size, sha256=hashlib.sha256(data[cursor:cursor + size]).hexdigest())
        require(size == row["sourceBytes"] and data[cursor + size:cursor + size + 1] == b"\n"
                and hashlib.sha256(data[cursor:cursor + size]).hexdigest() == row["sha256"],
                "source mismatch " + row["id"])
        cursor += size + 1
    require(cursor == len(data), "unexpected git source material")


def released(root, spec, receipt):
    label, rev, pin, count = spec
    require(b.direct_file(receipt) and b.sha256(receipt) == pin, "unrecognized receipt for " + label)
    j = b.strict_json(receipt)
    require(j["schema"] == "cxc.native-self-bootstrap.v2" and j["status"] == "accepted"
            and j["stage"] == "S40" and j["safety"] == "ordinary-native"
            and j["sourceCount"] == len(j["sourceInventory"]) == count, "incomplete baseline " + label)
    rows = [clean_row(r) for r in j["sourceInventory"]]
    require(len({r["id"] for r in rows}) == count, "duplicate source " + label)
    for g in (j["generation1"], j["generation2"]):
        require(g["attempted"] == g["accepted"] == count == len(g["actions"]) and not g["notAttempted"]
                and g["link"]["accepted"] is True, "incomplete generation " + label)
        for r, a in zip(rows, g["actions"]):
            require(a["id"] == r["id"] and a["sourceSha256"] == r["sha256"] and a["accepted"] is True
                    and a["rc"] == 0 and "--strict" not in a["argv"], "wrong ordinary action " + r["id"])
    verify_blobs(root, rev, rows)
    return rows


def reasons(root, old, new):
    # Commit history is provenance for each changed path. Include edits
    # spanning more than one feature and preserve their chronological order.
    log = git(root, "log", "--reverse", "--format=%x1e%H %s", "--name-only",
              old + ".." + new, "--", "dev").decode("utf-8")
    ret = collections.defaultdict(list)
    for part in log.split("\x1e")[1:]:
        title, *files = part.splitlines()
        revision, subject = title.split(" ", 1)
        for path in files:
            if path:
                ret[path].append({"commit": revision, "subject": subject})
    return ret


def compare(before, after, changes):
    old = {r["id"]: r for r in before}
    new = {r["id"]: r for r in after}
    require(len(old) == len(before) and len(new) == len(after), "duplicate source id")
    require(not old.keys() - new.keys(), "required production action removed")
    diffs = []
    for key, row in new.items():
        if old.get(key) == row:
            continue
        history = changes.get(row["relative"])
        require(history, "missing change provenance for " + key)
        diffs.append({"id": key, "kind": "changed" if key in old else "added",
                      "before": old.get(key, {}).get("sha256"), "after": row["sha256"],
                      "history": history})
    return diffs


def refusal_snapshot(directory, expected):
    """Inspect the pinned all-refused entry attempt, never a later positive build."""
    path = directory / "receipt.json"
    require(b.sha256(path) == "54333a69a90a7e6a56658ba8df45db1531f51d4c8e556da553f4eb6b804a580a",
            "not the original strict entry attempt")
    data = b.strict_json(path)
    require(data["stage"] == "S40strict" and data["safety"] == "strict" and data["status"] == "blocked"
            and [clean_row(r) for r in data["sourceInventory"]] == expected, "stage or inventory changed")
    g = data["generation1"]
    require(g["attempted"] == len(g["actions"]) == len(expected) and g["accepted"] == g["notAttempted"] == 0
            and g["link"] is None and not data["generation2"]["actions"], "unexpected production credit")
    locations = collections.Counter()
    rows = []
    cap = 64
    for r, a in zip(expected, g["actions"]):
        key = r["id"]
        folder = directory / "generation1" / "objects" / key
        require(a["id"] == key and a["sourceSha256"] == r["sha256"] and a["rc"] == 1
                and a["accepted"] is False and not a["objectBytes"] and not (folder / "unit.obj").exists()
                and not a["timedOut"] and a["argv"].count("--strict") == 1, "bad refusal " + key)
        policy, *issues, summary = b.strict_json(folder / "safety.jsonl", lines=True)
        diag = b.strict_json(folder / "diagnostics.json")
        require(policy == a["safetyPolicy"] and policy["mode"] == 1 and summary == a["safetySummary"]
                and summary["accepted"] is False and not summary["objectBytes"]
                and 0 < len(issues) == summary["errors"] <= cap
                and diag["source"] == a["source"] and diag["accepted"] is False and diag["complete"] is True
                and len(issues) == len(diag["diagnostics"]), "inconsistent sidecars " + key)
        for issue, d in zip(issues, diag["diagnostics"]):
            require(d["stage"] == "strict" and issue["kind"] == "diagnostic" and
                    (issue["message"], issue["code"]) == (d["message"], d["code"]), "diagnostic conflict " + key)
            loc = d["location"]
            if loc:
                require((issue["line"], issue["column"], issue["file"]) ==
                        (loc["line"], loc["column"], loc["file"]), "location conflict " + key)
        first = issues[0]
        where = first["file"]
        for prefix, label in ((data["sourceRoot"], "source"), (data["seedSysroot"], "sysroot")):
            if where.startswith(prefix + "/"):
                where = label + where[len(prefix):]
        require(not Path(where).is_absolute(), "unexpected path")
        site = where + ":" + str(first["line"])
        locations[site] += 1
        rows.append(dict(id=key, first=site, code=first["code"], reason=first["message"],
                         displayed=len(issues), safetySha256=b.sha256(folder / "safety.jsonl"),
                         diagnosticSha256=b.sha256(folder / "diagnostics.json")))
    return dict(status="blocked", attempted=len(rows), accepted=0, linked=False,
                displayed=sum(r["displayed"] for r in rows), atCap=sum(r["displayed"] == cap for r in rows),
                firstSites=dict(locations.most_common()), rows=rows)


# Paths, flags, sizes, order and SHA-256 of the source contents. Independently
# replayable from Git and the public ID lists without local receipt paths.
INVENTORY_DIGESTS = (
    "eddf4f09783632896f3ffebd9337c7120fb40baeea91f20b80b8fe0ba779d6e0",
    "59edb96280b1f541bcd268382487f56d4674bb4e9a190ef7cd95ab5bf1d825d8",
    "4a19866ef356a983426049f5817a1aba9479632a9804b2979c60b1e881f66479",
)


def historical(root, paths):
    lock = root / "docs/drafts/s40strict-cxc-sources.json"
    if paths:
        rows = [released(root, spec, p.resolve(strict=True)) for spec, p in zip(RELEASES, paths)]
        for group, digest in zip(rows, INVENTORY_DIGESTS):
            require(b.record_digest(group) == digest, "historical source commitment mismatch")
        return rows
    # Store only the ordered keys. Every byte and size is
    # recovered with cat-file from the full released commit.
    keys = json.loads(lock.read_text(), object_pairs_hook=b.unique_record)
    result = []
    for (label, revision, _, count), pin in zip(RELEASES, INVENTORY_DIGESTS):
        ordered = keys[label]
        require(len(ordered) == count == len(set(ordered)) and all(b.safe_source_id(k) for k in ordered),
                "bad source keys " + label)
        rows = [dict(id=k, relative=b.source_relative(k), flags=b.source_flags(k)) for k in ordered]
        verify_blobs(root, revision, rows, recover=True)
        require(b.record_digest(rows) == pin, "source inventory changed for " + label)
        result.append(rows)
    return result


def current(root, output):
    """Audit the actual Make selection and require a committed production tree."""
    items, _ = b.inventory(root, output)
    rows = [clean_row(dict(r, sha256=b.sha256(Path(r["source"])))) for r in items]
    revision = git(root, "rev-parse", "--verify", "HEAD").decode().strip()
    verify_blobs(root, revision, rows)
    require(not git(root, "diff", "--name-only", "HEAD", "--", "dev/frontend_source_sets.mk"),
            "uncommitted make inventory")
    return revision, rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--receipts", nargs=3, type=Path, metavar=("S40", "S40BLOOD", "S40HEADER"))
    parser.add_argument("--entry-attempt", type=Path, help="original blocked S40strict report directory")
    parser.add_argument("--current", action="store_true", help="also compare the checked-out production sources")
    args = parser.parse_args()
    root = args.source_root.resolve(strict=True)
    out = args.output.resolve()
    out.mkdir(parents=True)
    groups = historical(root, args.receipts)
    history = [(label, rev, rows) for (label, rev, _, _), rows in zip(RELEASES, groups)]
    if args.receipts:
        lock = {label: [r["id"] for r in rows] for label, _, rows in history}
        (out / "s40strict-cxc-sources.json").write_text(json.dumps(lock, indent=1) + "\n")
    if args.entry_attempt:
        j = refusal_snapshot(args.entry_attempt.resolve(strict=True), groups[-1])
        (out / "entry.json").write_text(json.dumps(j, indent=1) + "\n")
    if args.current:
        revision, rows = current(root, out)
        history.append(("S40strict", revision, rows))
    result = {"schema": "cxc.native-strict-inventory.v1", "stage": "S40strict",
              "acceptedGeneration": False, "inventories": []}
    previous = None
    for label, revision, rows in history:
        rec = dict(label=label, revision=revision, units=len(rows), inventorySha256=b.record_digest(rows),
                   bytes=sum(row["sourceBytes"] for row in rows))
        if previous:
            rec["diff"] = compare(previous[1], rows, reasons(root, previous[0], revision))
        result["inventories"].append(rec)
        previous = revision, rows
        print(label, len(rows), "changes", len(rec.get("diff", [])))
    (out / "inventory.json").write_text(json.dumps(result, indent=1) + "\n")


if __name__ == "__main__":
    main()
