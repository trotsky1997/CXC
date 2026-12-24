#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Native SDK assembly unit cases with predefined products and a mocked CX process."""
import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

SDK = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SDK))
import build_native_workspace as driver
import native_sdk
import runtime_sources


class NativeWorkspaceAssembly(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="CXC native assembly ")
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name).resolve()
        self.root = self.folder / "workspace"
        self.root.mkdir()
        self.prefix = self.folder / "fresh sdk"
        self.target = "linux-x64"
        self.triple = "x86_64-pc-linux-gnu"
        self.configuration = "release"
        members = "\n".join(name + ' = "sdk/packages/' + name + '"' for name in runtime_sources.NAMES)
        (self.root / "cx.toml").write_text("[workspace]\n[workspace.members]\n" + members + "\n", encoding="utf-8")
        entries = []
        self.payloads = {}
        for name in runtime_sources.NAMES:
            member = self.root / "sdk/packages" / name
            member.mkdir(parents=True)
            config = ('[package]\nname = "' + name + '"\nversion = "0.3.0"\ncpp = 29\n'
                      '[native]\nkind = "static"\noutput = "lib' + name + '.a"\n')
            (member / "cx.toml").write_text(config, encoding="utf-8")
            # The product is not at a guessed default .cx path.
            artifact = self.folder / "explicit products" / name / ("lib" + name + ".a")
            artifact.parent.mkdir(parents=True)
            payload = ("archive fixture " + name).encode()
            artifact.write_bytes(payload)
            self.payloads[name] = payload
            entries.append({"node": "local:" + name, "component": name, "package": name,
                            "version": "0.3.0", "cpp": 29, "kind": "static", "path": str(artifact),
                            "configuration": self.configuration, "role": "target", "target": self.target,
                            "targetTriple": self.triple, "sourceKind": "workspace",
                            "sourceDirectory": str(member), "workspaceMember": "sdk/packages/" + name,
                            "linkStatus": "linked"})
        public = self.root / "sdk/runtime/include/cx"
        public.mkdir(parents=True)
        (public / "stdio.hpp").write_text("public standalone FILE declarations\n", encoding="utf-8")
        (public / "std.cppm").write_text("export module std;\n", encoding="utf-8")
        overlays = self.root / "sdk/libstdcxx/cxlib"
        overlays.mkdir(parents=True)
        (overlays / "cstdio").write_text("standalone cstdio overlay\n", encoding="utf-8")
        self.document = {"schema": 1, "outputs": {}, "artifactReport": {
            "format": native_sdk.FORMAT, "command": "build", "status": "produced", "ok": True,
            "workspace": str(self.root), "target": self.target, "targetTriple": self.triple,
            "configuration": self.configuration, "artifacts": entries}}

    def runner(self, document=None, code=0, stderr=b""):
        document = self.document if document is None else document
        return mock.Mock(return_value=subprocess.CompletedProcess(
            [], code, json.dumps(document).encode("utf-8"), stderr))

    def select(self, document=None):
        return native_sdk.select_artifacts(self.document if document is None else document, self.root,
                                           target=self.target, triple=self.triple, configuration=self.configuration)

    def build(self, runner, prefix=True, report=None):
        return driver.build_native("cx.exe", "explicit-cxc.exe", self.target, True,
                                   self.prefix if prefix else None, self.triple, report,
                                   source_root=self.root, runner=runner)

    def test_build_boundary_and_transactional_install(self):
        runner = self.runner()
        original_compiler = os.environ.get("CX_CXC")
        result = self.build(runner)
        command = runner.call_args.args[0]
        self.assertEqual(command, ["cx.exe", "build", "--workspace", "--json", "--target", self.target, "--release"])
        self.assertEqual(runner.call_args.kwargs["cwd"], self.root)
        self.assertEqual(runner.call_args.kwargs["env"]["CX_CXC"], "explicit-cxc.exe")
        self.assertEqual(os.environ.get("CX_CXC"), original_compiler)
        self.assertEqual(result["status"], "assembled")
        for name, payload in self.payloads.items():
            destination = self.prefix / "lib/gcc" / self.triple / "17.0.0" / ("lib" + name + ".a")
            self.assertEqual(destination.read_bytes(), payload)
        self.assertEqual((self.prefix / "include/c++/17.0.0/cx/stdio.hpp").read_text(),
                         "public standalone FILE declarations\n")
        self.assertEqual((self.prefix / "include/c++/17.0.0/cxlib/cstdio").read_text(),
                         "standalone cstdio overlay\n")
        receipt = json.loads((self.prefix / "share/cxc/native-runtime-sdk.json").read_text())
        self.assertEqual(receipt["targetTriple"], self.triple)
        self.assertEqual(receipt["configuration"], "release")
        self.assertEqual(len(receipt["components"]), 5)
        self.assertEqual(receipt["headers"]["chronoClockHeader"], "underlying-header-not-included")

    def test_command_success_without_products_is_not_assembly(self):
        document = copy.deepcopy(self.document)
        document["artifactReport"]["artifacts"].pop()
        with self.assertRaises(driver.NativeBuildError) as raised:
            self.build(self.runner(document))
        self.assertEqual(raised.exception.stage, "artifacts")
        self.assertFalse(self.prefix.exists())

    def test_plain_outputs_are_not_substituted_for_component_identity(self):
        document = {"schema": 1, "outputs": {"cxlibc": self.document["artifactReport"]["artifacts"][0]["path"]}}
        with self.assertRaisesRegex(ValueError, "artifactReport"):
            self.select(document)

    def test_target_and_configuration_are_not_mixed(self):
        for field, value in (("target", "windows-x64-gnu"), ("targetTriple", "x86_64-w64-mingw32"),
                             ("configuration", "dev"), ("status", "pending"), ("ok", False), ("command", "check")):
            with self.subTest(field=field):
                document = copy.deepcopy(self.document)
                document["artifactReport"][field] = value
                with self.assertRaises(ValueError):
                    self.select(document)

    def test_runtime_package_ownership_and_link_results_are_explicit(self):
        for field, value in (("role", "host"), ("sourceKind", "registry"), ("kind", "app"),
                             ("package", "unrelated"), ("version", "0.1.0"), ("cpp", 23),
                             ("workspaceMember", "sdk/packages/unrelated"), ("linkStatus", "pending"),
                             ("configuration", "dev"), ("path", "guessed/libcxlibc.a")):
            with self.subTest(field=field):
                document = copy.deepcopy(self.document)
                document["artifactReport"]["artifacts"][0][field] = value
                with self.assertRaises(ValueError):
                    self.select(document)

    def test_duplicate_component_and_foreign_workspace(self):
        document = copy.deepcopy(self.document)
        document["artifactReport"]["artifacts"].append(copy.deepcopy(document["artifactReport"]["artifacts"][0]))
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            self.select(document)
        document = copy.deepcopy(self.document)
        document["artifactReport"]["workspace"] = str(self.folder)
        with self.assertRaisesRegex(ValueError, "workspace"):
            self.select(document)

    def test_existing_prefix_is_left_in_place_before_build(self):
        self.prefix.mkdir()
        marker = self.prefix / "existing release.txt"
        marker.write_text("keep this SDK", encoding="utf-8")
        runner = self.runner()
        with self.assertRaisesRegex(ValueError, "already exists"):
            self.build(runner)
        runner.assert_not_called()
        self.assertEqual(marker.read_text(), "keep this SDK")

    def test_failed_build_cannot_assemble(self):
        runner = self.runner(code=2, stderr=b"compiler action failed")
        with self.assertRaises(driver.NativeBuildError) as raised:
            self.build(runner)
        self.assertEqual(raised.exception.stage, "build")
        self.assertEqual(raised.exception.exit_code, 2)
        self.assertFalse(self.prefix.exists())

    def test_new_prefix_is_not_nested_inside_an_existing_sdk(self):
        existing = self.folder / "existing-sdk"
        marker = existing / "share/cxc/sdk.json"
        marker.parent.mkdir(parents=True)
        marker.write_text("existing SDK metadata", encoding="utf-8")
        self.prefix = existing / "new-child"
        runner = self.runner()
        with self.assertRaisesRegex(ValueError, "outside an existing SDK"):
            self.build(runner)
        runner.assert_not_called()
        self.assertEqual(marker.read_text(), "existing SDK metadata")

    def test_copy_failure_removes_only_its_owned_staging_tree(self):
        neighbor = self.folder / "neighbor"
        neighbor.mkdir()
        marker = neighbor / "keep"
        marker.write_text("unrelated", encoding="utf-8")
        selected = self.select()
        original = runtime_sources._copy_atomic
        calls = 0
        def partial(source, destination):
            nonlocal calls
            calls += 1
            if calls == 2:
                raise OSError("simulated copy interruption")
            return original(source, destination)
        with mock.patch.object(runtime_sources, "_copy_atomic", side_effect=partial):
            with self.assertRaises(OSError):
                native_sdk.assemble(self.prefix, selected, self.root)
        self.assertFalse(self.prefix.exists())
        self.assertFalse(list(self.folder.glob(".fresh sdk.native-*")))
        self.assertEqual(marker.read_text(), "unrelated")

    def test_linked_archive_source_is_not_a_symlink(self):
        entry = self.document["artifactReport"]["artifacts"][0]
        source = Path(entry["path"])
        alias = source.with_name("link-" + source.name)
        try:
            alias.symlink_to(source)
        except (OSError, NotImplementedError):
            self.skipTest("symbolic links are unavailable for this unit case")
        entry["path"] = str(alias)
        with self.assertRaises(ValueError):
            self.select()

    def test_optional_report_contains_this_build_result(self):
        output = self.folder / "build-result.json"
        result = self.build(self.runner(), report=output)
        saved = json.loads(output.read_text())
        self.assertEqual(saved["sdk"]["prefix"], str(self.prefix))
        self.assertEqual(saved["artifactReport"], result["artifactReport"])
        runner = self.runner()
        with self.assertRaisesRegex(ValueError, "already exists"):
            driver.build_native("cx.exe", target=self.target, release=True, artifacts=output,
                                source_root=self.root, runner=runner)
        runner.assert_not_called()

    def test_report_failure_preserves_the_assembled_result(self):
        output = self.folder / "unwritable-report.json"
        original = Path.open
        def fail_report(path, *args, **kwargs):
            if path == output:
                raise OSError("simulated report write failure")
            return original(path, *args, **kwargs)
        with mock.patch.object(Path, "open", new=fail_report):
            with self.assertRaises(driver.NativeBuildError) as raised:
                self.build(self.runner(), report=output)
        self.assertEqual(raised.exception.stage, "report")
        self.assertEqual(raised.exception.partial["sdk"]["prefix"], str(self.prefix))
        self.assertTrue((self.prefix / "share/cxc/native-runtime-sdk.json").is_file())

    def test_build_only_does_not_create_an_sdk(self):
        result = self.build(self.runner(), prefix=False)
        self.assertEqual(result["status"], "built")
        self.assertNotIn("sdk", result)
        self.assertFalse(self.prefix.exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)
