#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build CXC using native CX and assemble reported standalone runtime products."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

import native_sdk
import runtime_sources

SDK = Path(__file__).resolve().parent
ROOT = SDK.parent
PACKAGES = runtime_sources.NAMES
TRIPLES = native_sdk.TRIPLES


class NativeBuildError(RuntimeError):
    def __init__(self, message, stage="build", exit_code=None, partial=None):
        super().__init__(message)
        self.stage = stage
        self.exit_code = exit_code
        self.partial = partial


def build(prefix, compiler, triple, archiver):
    """Legacy API for the explicit GNU-family first runtime seed."""
    return runtime_sources.build(prefix, compiler, triple, archiver)


def artifact_paths(report, root=ROOT, *, target=None, triple=None, configuration="dev"):
    selected = native_sdk.select_artifacts(native_sdk.artifact_paths(report), root,
                                           target=target, triple=triple, configuration=configuration)
    return {name: entry["source"] for name, entry in selected["components"].items()}


def _new_report_file(report):
    if report is None:
        return None
    report = Path(report).absolute()
    if os.path.lexists(report):
        raise ValueError("native report output already exists: " + str(report))
    native_sdk._ordinary(report.parent, directory=True)
    return report


def build_native(cx, cxc=None, target=None, release=False, prefix=None, triple=None,
                 artifacts=None, *, source_root=ROOT, runner=None):
    source_root = Path(source_root).absolute()
    # Establish the requested package ownership before launching a compiler.
    native_sdk.workspace_packages(source_root)
    prefix = native_sdk.new_prefix(prefix) if prefix is not None else None
    report_file = _new_report_file(artifacts)
    command = [str(cx), "build", "--workspace", "--json"]
    if target:
        command += ["--target", target]
    if release:
        command.append("--release")
    environment = dict(os.environ)
    if cxc:
        environment["CX_CXC"] = str(cxc)
    # This is the actual native CX operation; no host-compiler substitute or
    # old bootstrap, self-host, inventory or comparison script is invoked.
    execute = subprocess.run if runner is None else runner
    process = execute(command, cwd=source_root, env=environment, stdin=subprocess.DEVNULL,
                      stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    if process.returncode:
        message = process.stderr or b"native CX build failed"
        if isinstance(message, bytes):
            message = message[-8192:].decode("utf-8", errors="replace")
        raise NativeBuildError(str(message), exit_code=process.returncode)
    try:
        document = native_sdk.build_document(process.stdout)
        selected = native_sdk.select_artifacts(document, source_root, target=target, triple=triple,
                                               configuration="release" if release else "dev")
    except (OSError, ValueError, KeyError) as error:
        raise NativeBuildError(str(error), stage="artifacts") from error
    output = {"format": "cxc-native-workspace/1", "ok": True, "status": "built",
              "target": selected["target"], "targetTriple": selected["targetTriple"],
              "configuration": selected["configuration"], "artifactReport": document["artifactReport"]}
    if prefix is not None:
        try:
            output["sdk"] = native_sdk.assemble(prefix, selected, source_root)
        except (OSError, ValueError) as error:
            raise NativeBuildError(str(error), stage="assembly") from error
        output["status"] = "assembled"
    if report_file is not None:
        try:
            if os.path.lexists(report_file):
                raise ValueError("native report output was created during the build: " + str(report_file))
            # An existing release record is not an editable destination.
            with report_file.open("x", encoding="utf-8", newline="\n") as stream:
                json.dump(output, stream, ensure_ascii=False, indent=2)
                stream.write("\n")
        except (OSError, ValueError) as error:
            raise NativeBuildError(str(error), stage="report", partial=output) from error
    return output


def main(argv=None):
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv and argv[0] not in ("native", "seed", "-h", "--help"):
        legacy = argparse.ArgumentParser(description="Build the explicit GNU runtime seed")
        legacy.add_argument("prefix", type=Path)
        legacy.add_argument("compiler")
        legacy.add_argument("triple", choices=TRIPLES)
        legacy.add_argument("archiver")
        args = legacy.parse_args(argv)
        build(args.prefix, args.compiler, args.triple, args.archiver)
        return 0
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    native = modes.add_parser("native", help="Use cx build --workspace --json and consume its actual artifact report")
    native.add_argument("--cx", required=True)
    native.add_argument("--cxc", help="Explicit compiler used by the native workspace")
    native.add_argument("--target")
    native.add_argument("--release", action="store_true")
    native.add_argument("--prefix", type=Path, help="New runtime SDK layer directory; its parent must already exist")
    native.add_argument("--triple", choices=TRIPLES, help="Require this reported SDK target triple")
    native.add_argument("--report", "--artifacts", dest="artifacts", type=Path,
                        help="Write this invocation's result to a new JSON report file")
    seed = modes.add_parser("seed", help="First runtime seed using an explicitly named GNU-family compiler")
    seed.add_argument("prefix", type=Path)
    seed.add_argument("compiler")
    seed.add_argument("triple", choices=TRIPLES)
    seed.add_argument("archiver")
    args = parser.parse_args(argv)
    try:
        if args.mode == "seed":
            build(args.prefix, args.compiler, args.triple, args.archiver)
        else:
            result = build_native(args.cx, args.cxc, args.target, args.release,
                                  args.prefix, args.triple, args.artifacts)
            print(json.dumps(result, ensure_ascii=False, indent=2))
    except (OSError, ValueError, NativeBuildError) as error:
        failure = {"format": "cxc-native-workspace/1", "ok": False,
                   "stage": getattr(error, "stage", "inputs"), "error": str(error)}
        if getattr(error, "exit_code", None) is not None:
            failure["buildExitCode"] = error.exit_code
        if getattr(error, "partial", None) is not None:
            failure["result"] = error.partial
        print(json.dumps(failure, ensure_ascii=False, indent=2), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
