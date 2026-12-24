#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Assemble explicitly reported native runtime products into a fresh SDK layer."""
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import stat
import tempfile
import tomllib

import runtime_sources

ROOT = Path(__file__).resolve().parent.parent
FORMAT = "cx-build-artifacts/1"
ASSEMBLY = "cxc-native-runtime-sdk/1"
TRIPLES = ("x86_64-pc-linux-gnu", "x86_64-w64-mingw32")
MAX_REPORT_BYTES = 64 * 1024 * 1024


def _ordinary(path, directory=False):
    path = Path(path)
    info = path.lstat()
    if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
        raise ValueError("SDK input is a link or reparse point: " + str(path))
    wanted = stat.S_ISDIR if directory else stat.S_ISREG
    if not wanted(info.st_mode):
        raise ValueError("SDK input has the wrong file kind: " + str(path))
    for parent in path.absolute().parents:
        entry = parent.lstat()
        if stat.S_ISLNK(entry.st_mode) or getattr(entry, "st_file_attributes", 0) & 0x400:
            raise ValueError("SDK input crosses a link or reparse point: " + str(parent))
    return path


def new_prefix(prefix):
    prefix = Path(prefix).absolute()
    if not prefix.name or prefix == prefix.parent:
        raise ValueError("SDK prefix must name a new directory")
    if os.path.lexists(prefix):
        raise ValueError("SDK prefix already exists: " + str(prefix))
    _ordinary(prefix.parent, directory=True)
    for ancestor in prefix.parents:
        if (ancestor / "share/cxc/sdk.json").is_file() or (ancestor / "toolchain.json").is_file():
            raise ValueError("new SDK prefix must remain outside an existing SDK: " + str(ancestor))
    return prefix


def workspace_packages(root=ROOT):
    root = Path(root).absolute()
    manifest = _ordinary(root / "cx.toml")
    document = tomllib.loads(manifest.read_text(encoding="utf-8"))
    members = document.get("workspace", {}).get("members", {})
    result = {}
    for name in runtime_sources.NAMES:
        relative = members.get(name)
        if not isinstance(relative, str) or not relative:
            raise ValueError("missing runtime workspace member " + name)
        member = PurePosixPath(relative.replace("\\", "/"))
        if member.is_absolute() or ".." in member.parts or ":" in relative:
            raise ValueError("runtime member must remain within the workspace: " + name)
        directory = root.joinpath(*member.parts)
        config = tomllib.loads(_ordinary(directory / "cx.toml").read_text(encoding="utf-8"))
        package, native = config.get("package", {}), config.get("native", {})
        if package.get("name") != name or package.get("cpp") != 29 or native.get("kind") != "static":
            raise ValueError("runtime member has an unsupported package contract: " + name)
        result[name] = {"member": str(member), "directory": directory, "package": package, "native": native}
    return root, result


def build_document(data):
    if not isinstance(data, (str, bytes)) or len(data) > MAX_REPORT_BYTES:
        raise ValueError("native build did not return a bounded JSON report")
    document = json.loads(data)
    if not isinstance(document, dict):
        raise ValueError("native build report must be an object")
    return document


def select_artifacts(document, root=ROOT, *, target=None, triple=None, configuration="dev"):
    root, packages = workspace_packages(root)
    report = document.get("artifactReport") if isinstance(document, dict) else None
    if not isinstance(report, dict) or report.get("format") != FORMAT:
        raise ValueError("native CX build must provide artifactReport " + FORMAT)
    if report.get("command") != "build" or report.get("status") != "produced" or report.get("ok") is not True:
        raise ValueError("the native artifact report does not describe a completed build")
    reported_workspace = report.get("workspace")
    if not isinstance(reported_workspace, str) or Path(reported_workspace) != root:
        raise ValueError("artifact report belongs to a different workspace")
    selected_target = report.get("target")
    selected_triple = report.get("targetTriple")
    if not isinstance(selected_target, str) or not selected_target:
        raise ValueError("artifact report has no target")
    if target is not None and selected_target != target:
        raise ValueError("artifact report target differs from the requested target")
    if selected_triple not in TRIPLES or (triple is not None and selected_triple != triple):
        raise ValueError("artifact report target triple differs from the requested SDK")
    if configuration not in ("dev", "release") or report.get("configuration") != configuration:
        raise ValueError("artifact report configuration differs from the requested build")
    entries = report.get("artifacts")
    if not isinstance(entries, list) or len(entries) > 65536:
        raise ValueError("artifact report must contain a bounded artifact array")
    selected = {}
    for entry in entries:
        if not isinstance(entry, dict):
            raise ValueError("artifact entry must be an object")
        name = entry.get("component")
        if name not in packages:
            continue
        if name in selected:
            raise ValueError("ambiguous runtime artifact " + name)
        package = packages[name]
        if (entry.get("role") != "target" or entry.get("sourceKind") != "workspace"
                or entry.get("target") != selected_target or entry.get("targetTriple") != selected_triple
                or entry.get("configuration") != configuration):
            raise ValueError("runtime artifact mixes source, target or configuration: " + name)
        if (entry.get("package") != name or entry.get("version") != package["package"].get("version")
                or entry.get("cpp") != package["package"]["cpp"] or entry.get("kind") != "static"):
            raise ValueError("runtime artifact does not match its workspace package: " + name)
        source_directory = entry.get("sourceDirectory")
        member = entry.get("workspaceMember")
        if (not isinstance(member, str) or member.replace("\\", "/") != package["member"] or not isinstance(source_directory, str)
                or Path(source_directory) != package["directory"]):
            raise ValueError("runtime artifact has a different workspace owner: " + name)
        if entry.get("linkStatus") in (None, "", "pending", "failed", "blocked", "error"):
            raise ValueError("runtime artifact has no completed link result: " + name)
        source = entry.get("path")
        if not isinstance(source, str) or not Path(source).is_absolute():
            raise ValueError("runtime artifact path must be explicit and absolute: " + name)
        native = package["native"]
        field = "output-release" if configuration == "release" else "output-dev"
        expected_name = native.get(field, native.get("output"))
        archive = _ordinary(Path(source))
        if archive.name != expected_name or archive.name != "lib" + name + ".a":
            raise ValueError("runtime artifact has an unexpected archive name: " + name)
        selected[name] = {"source": archive, "package": entry["package"], "version": entry["version"],
                          "node": entry.get("node"), "linkStatus": entry["linkStatus"]}
    missing = set(packages) - set(selected)
    if missing:
        raise ValueError("native build did not report runtime components: " + ", ".join(sorted(missing)))
    return {"format": ASSEMBLY, "workspace": str(root), "target": selected_target,
            "targetTriple": selected_triple, "configuration": configuration, "components": selected}


def artifact_paths(report):
    """Read a native report; paths are never synthesized from package names."""
    report = _ordinary(Path(report).absolute())
    if report.stat().st_size > MAX_REPORT_BYTES:
        raise ValueError("artifact report is too large")
    return build_document(report.read_bytes())


def _cleanup_stage(stage, parent):
    if stage is None or not os.path.lexists(stage):
        return
    stage, parent = Path(stage).absolute(), Path(parent).absolute()
    if stage.parent != parent or stage == parent or stage.resolve().parent != parent.resolve():
        raise ValueError("refusing to remove an unexpected SDK staging directory")
    _ordinary(stage, directory=True)
    shutil.rmtree(stage)


def assemble(prefix, selection, root=ROOT):
    """Commit a complete runtime SDK layer; an existing SDK is never replaced."""
    prefix = new_prefix(prefix)
    stage = Path(tempfile.mkdtemp(prefix="." + prefix.name + ".native-", dir=prefix.parent))
    try:
        archives = {name: entry["source"] for name, entry in selection["components"].items()}
        runtime_sources.install_archives(stage, selection["targetTriple"], archives)
        headers = runtime_sources.install_headers(stage, root=Path(root))
        components = []
        for name in runtime_sources.NAMES:
            component = selection["components"][name]
            components.append({"component": name, "package": component["package"], "version": component["version"],
                               "node": component["node"], "linkStatus": component["linkStatus"],
                               "path": "lib/gcc/" + selection["targetTriple"] + "/17.0.0/lib" + name + ".a"})
        receipt = {"format": ASSEMBLY, "ok": True, "status": "assembled",
                   "scope": "standalone runtime libraries, CX public headers and standard overlays",
                   "workspace": selection["workspace"], "target": selection["target"],
                   "targetTriple": selection["targetTriple"], "configuration": selection["configuration"],
                   "components": components, "headers": headers,
                   "toolchainBoundary": "GNU frontends and underlying standard headers are separate seed inputs"}
        record = stage / "share/cxc/native-runtime-sdk.json"
        runtime_sources._make_directory(record.parent)
        record.write_text(json.dumps(receipt, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        if os.path.lexists(prefix):
            raise ValueError("SDK prefix was created during assembly: " + str(prefix))
        stage.rename(prefix)
        stage = None
        return {**receipt, "prefix": str(prefix)}
    finally:
        _cleanup_stage(stage, prefix.parent)
