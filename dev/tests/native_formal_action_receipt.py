"""Development-only actual action ledger; no semantic proof or admission."""
# SPDX-License-Identifier: Apache-2.0
import json
import os
import re
import signal
import subprocess
import time
from pathlib import Path


class ActionReceiptError(RuntimeError):
    pass


def require(ok, message):
    if not ok:
        raise ActionReceiptError(message)


def identity(path):
    path = Path(path).resolve(strict=True)
    st = path.stat()
    return {"path": str(path), "device": st.st_dev, "inode": st.st_ino,
            "bytes": st.st_size, "mtimeNs": st.st_mtime_ns,
            "ctimeNs": st.st_ctime_ns, "directory": path.is_dir()}


def same_files(rows):
    try:
        return all(identity(row["path"]) == row for row in rows)
    except OSError:
        return False


class ActionLedger:
    """One fresh directory, explicit action IDs, optional prior raw lineage.

    Retention checks only actual file identity and explicit expected argv.
    This is not content authentication, and never certifies compiler facts.
    """
    schema = "cxc.formal-action-receipts/1"

    def __init__(self, directory, *, resume_from=None):
        self.directory = Path(directory).resolve()
        self.directory.mkdir(parents=True, exist_ok=False)
        self.previous = {}
        self.resume_from = None
        if resume_from is not None:
            prior = Path(resume_from).resolve(strict=True)
            require(prior != self.directory, "resume directory must differ")
            data = json.loads((prior / "formal-actions.json").read_text())
            require(data.get("schema") == self.schema and
                    data.get("directory") == str(prior), "invalid prior ledger")
            self.previous = data["actions"]
            self.resume_from = str(prior)
        self.actions = {}
        self._save()

    def _save(self):
        target = self.directory / "formal-actions.json"
        temp = self.directory / ".formal-actions.tmp"
        temp.write_text(json.dumps({"schema": self.schema,
                                    "directory": str(self.directory),
                                    "resumeFrom": self.resume_from,
                                    "actions": self.actions}, indent=2) + "\n")
        temp.replace(target)

    @staticmethod
    def _label(label):
        require(isinstance(label, str) and
                re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", label) is not None,
                "invalid action label")

    def _output(self, path):
        path = Path(path).resolve()
        require(path.is_relative_to(self.directory) and
                path != self.directory, "output outside fresh receipt directory")
        return path

    @staticmethod
    def _absent(paths):
        return all(not Path(p).exists() and not Path(p).is_symlink() for p in paths)

    def run(self, label, argv, *, inputs, outputs=(), absent=(),
            expected_rc=0, timeout=120):
        self._label(label)
        require(label not in self.actions and label not in self.previous,
                "action already recorded; use retain, never replay")
        argv = list(map(str, argv))
        require(argv and Path(argv[0]).is_absolute() and
                Path(argv[0]).is_file(), "explicit executable path required")
        require(type(expected_rc) is int and timeout > 0, "invalid action contract")
        output_paths = [self._output(p) for p in outputs]
        absent_paths = [self._output(p) for p in absent]
        stdout = self._output(self.directory / (label + ".stdout"))
        stderr = self._output(self.directory / (label + ".stderr"))
        all_outputs = [stdout, stderr, *output_paths, *absent_paths]
        require(len(set(all_outputs)) == len(all_outputs) and
                self._absent(all_outputs), "output already exists or overlaps")
        # Explicit runtime inputs and executable are recorded before launch.
        watched = list(dict.fromkeys([Path(argv[0]).resolve(strict=True),
                                      *(Path(p).resolve(strict=True) for p in inputs)]))
        row = {"argv": argv, "cwd": str(self.directory),
               "expectedRc": expected_rc, "timeoutSeconds": timeout,
               "inputs": [identity(p) for p in watched],
               "expectedOutputs": list(map(str, output_paths)),
               "expectedAbsent": list(map(str, absent_paths)),
               "status": "running", "rc": None, "elapsedNs": None,
               "rawOrigin": str(self.directory), "outputs": []}
        self.actions[label] = row
        self._save()
        start = time.monotonic_ns()
        try:
            with stdout.open("xb") as out, stderr.open("xb") as err:
                # On the selected Linux development host, terminate only the
                # new action's own process group on timeout (e.g. a trace
                # wrapper and compiler), never another lane's processes.
                with subprocess.Popen(argv, cwd=self.directory, stdout=out,
                                      stderr=err, start_new_session=(os.name == "posix")) as process:
                    try:
                        rc = process.wait(timeout=timeout)
                    except subprocess.TimeoutExpired:
                        try:
                            if os.name == "posix":
                                os.killpg(process.pid, signal.SIGKILL)
                            else:
                                process.kill()
                        except ProcessLookupError:
                            pass
                        process.wait()
                        row["status"] = "timeout"
                    else:
                        row["rc"] = rc
                        row["status"] = "executed" if rc == expected_rc else "failed-process"
        except OSError as exc:
            row["status"] = "launch-failed"
            row["error"] = str(exc)
        finally:
            row["elapsedNs"] = time.monotonic_ns() - start
            row["outputs"] = [identity(p) for p in [stdout, stderr, *output_paths, *absent_paths]
                              if p.exists()]
            if row["status"] == "executed":
                if not same_files(row["inputs"]):
                    row["status"] = "input-identity-changed"
                elif not all(p.is_file() for p in output_paths) or not self._absent(absent_paths):
                    row["status"] = "output-contract-mismatch"
            self._save()
        require(row["status"] == "executed", (label, row["status"], row["rc"]))
        return row

    def retain(self, label, argv, *, inputs, outputs=(), absent=(), expected_rc=0):
        """Revalidate prior action, never start a process or copy its raw files.

        The caller must use the original actual argv and prior output paths.
        Prior executed-but-unobserved records can be re-observed; a process
        failure cannot be converted into success by retention.
        """
        self._label(label)
        require(label not in self.actions and label in self.previous,
                "retained action does not exist or already recorded")
        row = self.previous[label]
        argv = list(map(str, argv))
        watched = list(dict.fromkeys([Path(argv[0]).resolve(strict=True),
                                      *(Path(p).resolve(strict=True) for p in inputs)]))
        require(row.get("status") in ("executed", "observed", "expected-refusal",
                                     "pending", "observer-failed"), "prior process not retainable")
        require(row.get("argv") == argv and row.get("expectedRc") == expected_rc and
                row.get("rc") == expected_rc and
                row.get("inputs") == [identity(p) for p in watched], "prior action identity mismatch")
        require(row.get("expectedOutputs") == [str(Path(p).resolve()) for p in outputs] and
                row.get("expectedAbsent") == [str(Path(p).resolve()) for p in absent],
                "prior output contract mismatch")
        origin = Path(row["rawOrigin"]).resolve(strict=True)
        required_raw = {str(origin / (label + ".stdout")), str(origin / (label + ".stderr")),
                        *row["expectedOutputs"]}
        require({file["path"] for file in row["outputs"]} == required_raw and
                same_files(row["outputs"]) and self._absent(row["expectedAbsent"]) and
                all(Path(p).is_file() for p in row["expectedOutputs"]),
                "prior raw evidence changed or missing")
        # Re-observe instead of silently inheriting a previously accepted predicate.
        row = dict(row, retainedFrom=self.resume_from, status="executed")
        self.actions[label] = row
        self._save()
        return row

    def observe(self, label, status, reason=""):
        """Record caller-owned diagnostic observation, never final admission."""
        row = self.actions[label]
        require(row["status"] == "executed", "action not awaiting observation")
        require(status in ("observed", "expected-refusal", "pending", "observer-failed"),
                "invalid development observation status")
        require(status != "expected-refusal" or row["rc"] != 0,
                "refusal observation requires actual nonzero process")
        require(same_files(row["inputs"]) and same_files(row["outputs"]) and
                self._absent(row["expectedAbsent"]), "observation evidence changed")
        row["status"] = status
        row["observationReason"] = str(reason)
        self._save()
