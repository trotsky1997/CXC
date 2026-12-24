"""Interpreter, driver and persistent REPL invocation tests.

The source is provided for an explicit future test invocation. It is not imported
by a product command, Makefile all/install target, editor hook or SDK assembly.
Every process is an explicitly supplied local component, started without a shell.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from typing import Any, Sequence

FIXTURES = Path(__file__).parent / "fixtures" / "interpreter"


class CliTests(unittest.TestCase):
    interpreter: str
    repl: str
    cxc: str | None = None

    def tool(self, executable: str, args: Sequence[str], *,
             input_text: str | None = None, cwd: Path | None = None) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [executable, *args], input=input_text, text=True,
            encoding="utf-8", capture_output=True, check=False, timeout=15,
            shell=False, cwd=cwd, env={**os.environ, "NO_COLOR": "1"},
        )

    def record(self, result: subprocess.CompletedProcess[str], success: bool = True) -> dict[str, Any]:
        self.assertEqual(result.returncode == 0, success, result.stderr or result.stdout)
        record = json.loads(result.stdout)
        self.assertIs(record["ok"], success)
        self.assertEqual(record["mode"], "interpret")
        return record

    def session(self, lines: Sequence[str], *, scripted: bool = False) -> list[dict[str, Any]]:
        args = ["--jsonl", "--script", "-"] if scripted else ["--jsonl"]
        result = self.tool(self.repl, args, input_text="\n".join(lines) + "\n")
        self.assertEqual(result.returncode, 0, result.stderr or result.stdout)
        return [json.loads(line) for line in result.stdout.splitlines()]

    def assert_value(self, record: dict[str, Any], expected: Any, kind: str | None = None) -> None:
        self.assertIs(record["ok"], True)
        self.assertEqual(record["value"], expected)
        if kind:
            self.assertEqual(record["type"], kind)
            self.assertEqual(record["result"]["type"], kind)

    def test_lowir_file_and_stdin_execute_the_same_typed_program(self) -> None:
        source = FIXTURES / "answer.lowir"
        self.assert_value(self.record(self.tool(self.interpreter, ["--json", str(source)])), 42, "i64")
        self.assert_value(self.record(self.tool(self.interpreter, ["--json", "-"],
                                               input_text=source.read_text(encoding="utf-8"))), 42, "i64")

    def test_explicit_entry_missing_symbol_and_instruction_budget(self) -> None:
        missing = self.record(self.tool(self.interpreter, [
            "--json", "--entry", "absent", str(FIXTURES / "answer.lowir")]), False)
        self.assertEqual(missing["error"]["code"], "missing_symbol")
        exhausted = self.record(self.tool(self.interpreter, [
            "--json", "--max-steps", "3", str(FIXTURES / "spin.lowir")]), False)
        self.assertEqual(exhausted["error"]["code"], "limit")
        self.assertIsInstance(exhausted["error"]["instruction"], int)

    def test_typed_scalar_entry_arguments_and_signature_errors(self) -> None:
        source = str(FIXTURES / "arguments.lowir")
        record = self.record(self.tool(self.interpreter, ["--json", "--entry", "add", "--arg", "i32:20", "--arg=i32:22", source]))
        self.assert_value(record, 42, "i32")
        self.assertEqual([item["value"] for item in record["arguments"]], [20, 22])
        floating = self.record(self.tool(self.interpreter, ["--json", "--entry", "amplify", "--arg", "f64:1.25", source]))
        self.assert_value(floating, 2.5, "f64")
        wrong = self.record(self.tool(self.interpreter, ["--json", "--entry", "add", "--arg", "i64:20", "--arg", "i32:22", source]), False)
        self.assertEqual(wrong["error"]["code"], "type")
        overflowing = self.record(self.tool(self.interpreter, ["--json", "--entry", "add", "--arg", "i32:2147483648", source]), False)
        self.assertEqual(overflowing["error"]["code"], "overflow")
        pointer = self.record(self.tool(self.interpreter, ["--json", "--arg", "ptr:4096", source]), False)
        self.assertEqual(pointer["error"]["code"], "unsupported")

    def test_owned_program_argv_uses_actual_pointer_cells_and_separate_string_mode(self) -> None:
        source = str(FIXTURES / "argv.lowir")
        record = self.record(self.tool(self.interpreter, ["--json", "--argv", "--program-name=demo", "--program-arg=(", source]))
        self.assert_value(record, 42, "i32")
        self.assertEqual(record["argumentMode"], "argv")
        self.assertEqual(record["argc"], 2)
        self.assertEqual(record["argv"], ["demo", "("])
        self.assertEqual(record["arguments"], [])
        count = str(FIXTURES / "argv-count.lowir")
        preserved = self.record(self.tool(self.interpreter, ["--json", "--argv", "--program-name=",
            "--program-arg=", "--program-arg=two words", "--program-arg=-flag", "--program-arg=é", count]))
        self.assert_value(preserved, 5, "i32")
        self.assertEqual(preserved["argv"], ["", "", "two words", "-flag", "é"])
        mixed = self.record(self.tool(self.interpreter, ["--json", "--argv", "--arg=i32:1", count]), False)
        self.assertIn("mutually exclusive", mixed["error"]["message"])
        missing_mode = self.record(self.tool(self.interpreter, ["--json", "--program-arg=x", count]), False)
        self.assertIn("require --argv", missing_mode["error"]["message"])
        limited = self.record(self.tool(self.interpreter, ["--json", "--argv", "--max-memory=8", count]), False)
        self.assertEqual(limited["error"]["code"], "limit")
        wrong_signature = self.record(self.tool(self.interpreter, ["--json", "--argv", str(FIXTURES / "answer.lowir")]), False)
        self.assertEqual(wrong_signature["error"]["code"], "unsupported")

    def test_program_argument_named_json_is_not_a_transport_option(self) -> None:
        result = self.tool(self.interpreter, ["--argv", "--program-arg", "--json", str(FIXTURES / "argv-count.lowir")])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), "i32 2")

    def test_global_storage_is_consumed_by_real_engine(self) -> None:
        self.assert_value(self.record(self.tool(self.interpreter, [
            "--json", str(FIXTURES / "global.lowir")])), 42, "i32")

    def test_program_output_is_separate_from_json_and_exact_bytes_are_retained(self) -> None:
        record = self.record(self.tool(self.interpreter, ["--json", str(FIXTURES / "output.lowir")]))
        self.assert_value(record, 65, "i32")
        self.assertEqual(record["stdout"], "A")
        self.assertEqual(record["stdoutBytesHex"], "41")
        raw = self.record(self.tool(self.interpreter, ["--json", str(FIXTURES / "output-byte.lowir")]))
        self.assertEqual(raw["stdout"], "\ufffd")
        self.assertEqual(raw["stdoutBytesHex"], "ff")

    def test_output_budget_returns_structured_error_and_json_input_is_disabled(self) -> None:
        limited = self.record(self.tool(self.interpreter, [
            "--json", "--max-output", "0", str(FIXTURES / "output.lowir")]), False)
        self.assertEqual(limited["error"]["code"], "limit")
        self.assertEqual(limited["stdoutBytesHex"], "")
        denied = self.record(self.tool(self.interpreter, [
            "--json", str(FIXTURES / "input.lowir")], input_text="Z"), False)
        self.assertEqual(denied["error"]["code"], "unsupported")
        live = self.tool(self.interpreter, [str(FIXTURES / "input.lowir")], input_text="Z")
        self.assertEqual(live.returncode, 0, live.stderr)
        self.assertEqual(live.stdout.strip(), "i32 90")

    def test_unicode_file_argument_is_preserved(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cxc-interpreter-") as directory:
            source = Path(directory) / "空格 input.lowir"
            source.write_text((FIXTURES / "answer.lowir").read_text(encoding="utf-8"), encoding="utf-8")
            self.assert_value(self.record(self.tool(self.interpreter, ["--json", str(source)])), 42)

    def test_repl_persistent_typed_values_assignment_and_functions(self) -> None:
        records = self.session([
            "int x = 7;", "x + 5", "x = x + 2;", "x",
            "int twice(int n) { return n * 2; }", "twice(x)", ":vars", ":functions",
        ])
        self.assertEqual(len(records), 8)
        self.assert_value(records[1], 12, "i32")
        self.assert_value(records[3], 9, "i32")
        self.assertIsNone(records[4]["value"])
        self.assert_value(records[5], 18, "i32")
        self.assertEqual(records[6]["variables"][0]["name"], "x")
        self.assertEqual(records[7]["functions"][0]["name"], "twice")

    def test_repl_failed_cell_preserves_state_and_history_reset_clears_both(self) -> None:
        records = self.session([
            "int kept = 41;", "missing_name + 1", "kept + 1",
            ":history missing", ":reset", "kept", ":history",
        ])
        self.assertIs(records[1]["ok"], False)
        self.assert_value(records[2], 42)
        entry = records[3]["entries"][0]
        self.assertEqual(entry["source"], "missing_name + 1")
        self.assertEqual(entry["errorCode"], "missing_symbol")
        self.assertIs(records[5]["ok"], False)
        self.assertEqual(len(records[6]["entries"]), 1)
        self.assertEqual(records[6]["entries"][0]["source"], "kept")

    def test_repl_multiline_function_and_pending_cancellation(self) -> None:
        records = self.session([
            "int twice(int n) {", "return n * 2;", "}", "twice(21)",
            "int abandoned(int x) {", ":cancel", "6 * 7",
        ])
        self.assertEqual(len(records), 4)
        self.assert_value(records[1], 42)
        self.assertEqual(records[2]["kind"], "cancelled")
        self.assert_value(records[3], 42)
        self.assertEqual(records[3]["cellStartLine"], 7)

    def test_repl_eval_and_script_exit_status_are_meaningful(self) -> None:
        self.assert_value(self.record(self.tool(self.repl, ["--jsonl", "--eval", "6 * 7"])), 42)
        missing = self.record(self.tool(self.repl, ["--jsonl", "--eval", "missing"]), False)
        self.assertEqual(missing["error"]["code"], "missing_symbol")
        self.assertIsNone(missing["error"]["location"]["line"])
        bad_script = self.tool(self.repl, ["--jsonl", "--script", "-"],
                               input_text="int kept = 41;\nmissing\nkept + 1\n")
        self.assertEqual(bad_script.returncode, 1)
        records = [json.loads(line) for line in bad_script.stdout.splitlines()]
        self.assertIs(records[1]["ok"], False)
        self.assert_value(records[2], 42)
        incomplete = self.tool(self.repl, ["--jsonl", "--script", "-"], input_text="int pending(int x) {\n")
        self.assertEqual(incomplete.returncode, 1)
        self.assertEqual(json.loads(incomplete.stdout)["error"]["code"], "syntax")

    def compiler(self) -> str:
        if self.cxc is None:
            self.skipTest("an explicit local --cxc path is required for native source integration cases")
        return self.cxc

    def test_driver_native_source_lowers_to_lowir_and_interprets_in_current_directory(self) -> None:
        compiler = self.compiler()
        with tempfile.TemporaryDirectory(prefix="cxc-interpret-driver-") as directory:
            cwd = Path(directory)
            source = cwd / "answer.cpp"
            source.write_text("int main() { return 6 * 7; }\n", encoding="utf-8")
            result = self.tool(compiler, ["--interpret", "--json", source.name], cwd=cwd)
            self.assert_value(self.record(result), 42, "i32")
            self.assertFalse((cwd / "a.out").exists())
            self.assertFalse((cwd / "a.exe").exists())
            self.assertEqual({item.name for item in cwd.iterdir()}, {"answer.cpp"})

    def test_driver_plan_names_both_real_stages_and_forwards_budgets(self) -> None:
        compiler = self.compiler()
        result = self.tool(compiler, [
            "--mode", "interpret", "--json", "--print-plan",
            "--interpret-max-steps", "17", str(FIXTURES / "answer.cpp")])
        self.assertEqual(result.returncode, 0, result.stderr)
        record = json.loads(result.stdout)
        self.assertEqual(record["mode"], "interpret")
        self.assertIs(record["machineCode"], False)
        self.assertIn("--emit-lowir", record["frontendArgv"])
        self.assertIn("--max-steps", record["interpreterArgv"])
        self.assertIn("17", record["interpreterArgv"])
        self.assertEqual(record["frontendArgv"][-1], "<temporary>/program-0.lowir")
        self.assertIs(record["capabilities"]["namedModules"], False)
        self.assertIs(record["capabilities"]["standardLibraryImport"], False)

    def test_driver_plain_c_and_explicit_c_dialect_use_native_c_lowering(self) -> None:
        compiler = self.compiler()
        self.assert_value(self.record(self.tool(compiler, ["--interpret", "--json", str(FIXTURES / "answer.c")])), 42, "i32")
        record = self.record(self.tool(compiler, ["--interpret", "--json", "-std=c11", "--interpret-entry", "add",
                                                "--interpret-arg", "i32:20", "--interpret-arg=i32:22", str(FIXTURES / "arguments.c")]))
        self.assert_value(record, 42, "i32")
        plan = self.tool(compiler, ["--interpret", "--json", "--print-plan", str(FIXTURES / "answer.c")])
        self.assertEqual(plan.returncode, 0, plan.stderr)
        self.assertIn("-std=c23", json.loads(plan.stdout)["frontendArgv"])

    def test_driver_owned_main_arguments_and_program_output(self) -> None:
        compiler = self.compiler()
        source = str(FIXTURES / "argv.c")
        arguments = ["--interpret", "--json", "--interpret-argv", "--interpret-program-name=demo",
            "--interpret-program-arg=A B", "--interpret-program-arg=", "--interpret-program-arg=-flag",
            "--interpret-program-arg=é", source]
        record = self.record(self.tool(compiler, arguments))
        self.assert_value(record, 42, "i32")
        self.assertEqual(record["argv"], ["demo", "A B", "", "-flag", "é"])
        self.assertEqual(record["stdout"], "demo\nA B\n\n-flag\né\n")
        plan = self.tool(compiler, ["--interpret", "--json", "--print-plan", "--interpret-argv",
            "--interpret-program-arg=--json", source])
        self.assertEqual(plan.returncode, 0, plan.stderr)
        planned = json.loads(plan.stdout)
        self.assertNotIn("--argv", planned["frontendArgv"])
        self.assertIn("--argv", planned["interpreterArgv"])
        self.assertIn("argv.c", planned["interpreterArgv"])
        self.assertIn("--program-arg", planned["interpreterArgv"])
        mixed = self.record(self.tool(compiler, ["--interpret", "--json", "--interpret-argv",
            "--interpret-arg=i32:1", source]), False)
        self.assertIn("mutually exclusive", mixed["error"]["message"])

    def test_driver_lowering_failure_preserves_raw_diagnostics_and_unknown_location(self) -> None:
        compiler = self.compiler()
        with tempfile.TemporaryDirectory(prefix="cxc-interpret-error-") as directory:
            source = Path(directory) / "bad.cpp"
            source.write_text("int main( {\n", encoding="utf-8")
            record = self.record(self.tool(compiler, ["--interpret", "--json", str(source)]), False)
            self.assertEqual(record["error"]["code"], "lowering")
            self.assertTrue(record["error"]["rawDiagnostics"])
            self.assertIsNone(record["error"]["location"])


    def test_driver_multiple_translation_units_share_the_real_program(self) -> None:
        compiler = self.compiler()
        for suffix in ("c", "cpp"):
            with self.subTest(language=suffix):
                sources = [str(FIXTURES / "multi" / f"main.{suffix}"),
                           str(FIXTURES / "multi" / f"answer.{suffix}")]
                self.assert_value(self.record(self.tool(compiler, ["--interpret", "--json", *sources])), 42, "i32")
        argv = self.record(self.tool(compiler, ["--interpret", "--json", "--interpret-argv",
            "--interpret-program-arg=x", str(FIXTURES / "multi/argv.cpp"),
            str(FIXTURES / "multi/answer.cpp")]))
        self.assert_value(argv, 42, "i32")
        self.assertEqual(argv["argv"], ["argv.cpp", "x"])

    def test_driver_plan_describes_each_source_and_all_lowir_inputs(self) -> None:
        compiler = self.compiler()
        sources = [str(FIXTURES / "multi/main.cpp"), str(FIXTURES / "multi/answer.cpp")]
        # A header/include operand with a source-looking suffix is never a TU.
        plan = self.tool(compiler, ["--interpret", "--json", "--plan", "--interpret-max-input=7",
            "-I", "include.cpp", "-include", "config.cpp", *sources])
        self.assertEqual(plan.returncode, 0, plan.stderr)
        record = json.loads(plan.stdout)
        self.assertEqual(record["sourceCount"], 2)
        self.assertEqual(record["language"], "c++")
        self.assertEqual([c["source"] for c in record["frontendCommands"]], sources)
        for index, command in enumerate(record["frontendCommands"]):
            self.assertEqual(command["lowir"], f"<temporary>/program-{index}.lowir")
            self.assertIn(sources[index], command["argv"])
            self.assertNotIn(sources[1-index], command["argv"])
            self.assertIn("include.cpp", command["argv"])
            self.assertIn("config.cpp", command["argv"])
        self.assertEqual(record["frontendArgv"], record["frontendCommands"][0]["argv"])
        self.assertEqual(record["interpreterArgv"][-2:],
                         ["<temporary>/program-0.lowir", "<temporary>/program-1.lowir"])
        budget = record["interpreterArgv"].index("--max-input")
        self.assertEqual(record["interpreterArgv"][budget+1], "7")
        mixed = self.record(self.tool(compiler, ["--interpret", "--json", "--plan",
            str(FIXTURES / "multi/main.c"), str(FIXTURES / "multi/answer.cpp")]), False)
        self.assertIn("mixed C and C++", mixed["error"]["message"])

    def test_later_lowering_failure_names_source_and_releases_private_outputs(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cxc-multi-error-") as directory:
            cwd = Path(directory)
            (cwd / "main.cpp").write_text("int answer(); int main(){return answer();}\n", encoding="utf-8")
            (cwd / "bad.cpp").write_text("int answer( {\n", encoding="utf-8")
            record = self.record(self.tool(self.compiler(),
                ["--interpret", "--json", "main.cpp", "bad.cpp"], cwd=cwd), False)
            self.assertEqual(record["error"]["code"], "lowering")
            self.assertIn("bad.cpp", record["error"]["message"])
            self.assertIn("bad.cpp", record["error"]["rawDiagnostics"])
            self.assertEqual({item.name for item in cwd.iterdir()}, {"main.cpp", "bad.cpp"})

    def test_explicit_memory_stream_and_wide_token_use_normal_source_entry(self) -> None:
        for name in ("memory-stream.c", "memory-stream.cpp", "wide-token.cpp"):
            with self.subTest(source=name):
                self.assert_value(self.record(self.tool(self.compiler(), ["--interpret", "--json",
                    "-I", str(Path(__file__).parents[2] / "sdk/runtime/include"),
                    str(FIXTURES / name)])), 42, "i32")

    def test_native_class_base_references_rethrow_and_partial_construction(self) -> None:
        for name in ("base-catch.cpp", "base-rethrow.cpp", "base-catch-access.cpp", "partial-construction.cpp"):
            with self.subTest(source=name):
                self.assert_value(self.record(self.tool(self.compiler(), ["--interpret", "--json",
                    str(FIXTURES / name)])), 42, "i32")

    def test_native_callbacks_virtual_dispatch_and_new_delete_have_normal_source_entries(self) -> None:
        for name in ("indirect-callback.c", "indirect-virtual.cpp", "indirect-throw.cpp", "cpp-new-delete.cpp"):
            with self.subTest(source=name):
                result = self.record(self.tool(self.compiler(), ["--interpret", "--json",
                    "--interpret-max-objects=256", str(FIXTURES / name)]))
                self.assert_value(result, 42, "i32")

    def test_sdk_freestanding_function_owns_clone_move_and_destroy_through_real_calls(self) -> None:
        source = Path(__file__).parents[2] / "sdk/examples/interpreter-callbacks/functional.cpp"
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            "--runtime=freestanding", "-fno-exceptions", "-fno-rtti",
            "--interpret-max-steps=1000000", "--interpret-max-objects=256", str(source)]))
        self.assert_value(result, 42, "i32")

    def test_local_static_retry_and_registered_destruction_use_normal_cpp_lowering(self) -> None:
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            str(FIXTURES / "static-local-retry.cpp")]))
        self.assert_value(result, 42, "i32")
        self.assertEqual(result["stdout"], "constructed\nmain\ndestroyed\n")
        recursive = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            str(FIXTURES / "static-local-recursive.cpp")]), False)
        self.assertEqual(recursive["error"]["code"], "terminated")
        self.assertIn("recursive initialization", recursive["error"]["message"])

    def test_c_atexit_callbacks_execute_in_actual_reverse_registration_order(self) -> None:
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json", str(FIXTURES / "atexit-order.c")]))
        self.assert_value(result, 42, "i32")
        self.assertEqual(result["stdout"], "main\nB\nC\nA\n")
        thrown = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            str(FIXTURES / "atexit-throw.cpp")]), False)
        self.assertEqual(thrown["error"]["code"], "terminated")
        self.assertIn("exit callback", thrown["error"]["message"])

    def test_sdk_static_session_keeps_stream_until_real_registered_exit(self) -> None:
        root = Path(__file__).parents[2]
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json", "-I",
            str(root / "sdk/runtime/include"), str(root / "sdk/examples/interpreter-static-session/main.cpp")]))
        self.assert_value(result, 42, "i32")
        self.assertEqual(result["stdout"], "static session initialized\nmain sees 42\nstatic session closed\n")

    def test_owned_sdk_memory_stream_uses_moves_release_and_real_destructor(self) -> None:
        source = FIXTURES / "owned-memory-stream.cpp"
        args = ["--interpret", "--json", "-I", str(Path(__file__).parents[2] / "sdk/runtime/include"), str(source)]
        self.assert_value(self.record(self.tool(self.compiler(), args)), 42, "i32")
        stale = self.record(self.tool(self.compiler(), [*args, "--interpret-entry", "stale_after_scope"]), False)
        self.assertEqual(stale["error"]["code"], "invalid_address")
        self.assertIn("closed memory stream", stale["error"]["message"])

    def test_sdk_owned_session_real_translation_units_and_failed_constructor_cleanup(self) -> None:
        root = Path(__file__).parents[2]
        example = root / "sdk/examples/interpreter-owned-session"
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            "--interpret-max-steps=800000", "--interpret-max-objects=256",
            "-I", str(root / "sdk/runtime/include"), "-I", str(example),
            str(example / "main.cpp"), str(example / "session.cpp")]))
        self.assert_value(result, 42, "i32")
        self.assertEqual(result["stdout"], "owned session = 42\n")

    def test_uncaught_class_error_has_actual_owned_source_filename(self) -> None:
        result = self.record(self.tool(self.compiler(), ["--interpret", "--json",
            str(FIXTURES / "uncaught-class.cpp")]), False)
        self.assertEqual(result["error"]["code"], "uncaught_exception")
        self.assertEqual(result["error"]["location"]["file"], "owned-lifetime.cpp")
        self.assertEqual(result["error"]["location"]["line"], 731)
        self.assertIsNotNone(result["error"]["location"]["column"])

    def test_raw_host_read_preserves_binary_bytes_and_obeys_input_budget(self) -> None:
        args = [self.compiler(), "--interpret", "-I",
                str(Path(__file__).parents[2] / "sdk/runtime/include"), str(FIXTURES / "read-bytes.cpp")]
        raw = subprocess.run(args, input=b"A\0\xff\r\n", capture_output=True, check=False,
                             timeout=15, shell=False, env={**os.environ, "NO_COLOR": "1"})
        self.assertEqual(raw.returncode, 0, raw.stderr)
        self.assertEqual(raw.stdout, b"A\0\xff\r\ni32 42\n")
        exhausted = subprocess.run([*args, "--interpret-max-input=3"], input=b"abcde",
            capture_output=True, check=False, timeout=15, shell=False,
            env={**os.environ, "NO_COLOR": "1"})
        self.assertNotEqual(exhausted.returncode, 0)
        self.assertIn(b"limit", exhausted.stderr)
        denied = self.record(self.tool(self.compiler(), ["--interpret", "--json", "-I",
            str(Path(__file__).parents[2] / "sdk/runtime/include"),
            str(FIXTURES / "read-bytes.cpp")], input_text="abcde"), False)
        self.assertEqual(denied["error"]["code"], "unsupported")


    def test_native_module_constructs_report_structured_unsupported(self) -> None:
        cases = [
            ("math.cppm", "export module sample.math;\n", "module-interface", "sample.math"),
            ("math.cpp", "module sample.math;\n", "module-implementation", "sample.math"),
            ("part.ixx", "export module sample.math:detail;\n", "module-partition", "sample.math:detail"),
            ("std.cpp", "import std;\n", "standard-library-import", "std"),
            ("compat.cpp", "import std.compat;\n", "standard-library-import", "std.compat"),
            ("import.cpp", "import sample.math;\n", "module-import", "sample.math"),
            ("header.cpp", "import <vector>;\n", "header-unit-import", "<vector>"),
        ]
        for filename, source, feature, name in cases:
            with self.subTest(feature=feature), tempfile.TemporaryDirectory(prefix="cxc-module-boundary-") as directory:
                file = Path(directory) / filename
                file.write_text(source, encoding="utf-8")
                record = self.record(self.tool(self.compiler(), ["--interpret", "--json", str(file)]), False)
                error = record["error"]
                self.assertEqual(error["code"], "unsupported")
                self.assertEqual(error["phase"], "module")
                self.assertEqual(error["feature"], feature)
                self.assertEqual(error["module"]["name"], name)
                self.assertIsNone(error["module"]["identity"])
                self.assertEqual(error["translationUnit"], str(file))
                self.assertEqual(error["location"]["line"], 1)
                self.assertEqual(error["location"]["column"], 1)
                self.assertTrue(error["rawDiagnostics"])

    def test_module_diagnostic_preserves_preprocessor_source_mapping(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cxc-module-mapping-") as directory:
            file = Path(directory) / "main.cpp"
            file.write_text('#line 73 "owned-input.cpp"\n#define LIBRARY std\nimport LIBRARY;\n', encoding="utf-8")
            record = self.record(self.tool(self.compiler(), ["--interpret", "--json", str(file)]), False)
            self.assertEqual(record["error"]["location"], {"file": "owned-input.cpp", "line": 74, "column": 1})
            self.assertEqual(record["error"]["module"]["name"], "std")

    def test_module_words_in_comments_inactive_code_and_identifiers_are_not_imports(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cxc-module-words-") as directory:
            file = Path(directory) / "main.cpp"
            file.write_text(
                '// import std;\n#if 0\nexport module unavailable;\n#endif\n'
                'const char* text="import std;";\n'
                'int import(int n){return n;} struct module {}; module object;\n'
                'int main(){int module=42;return import(module);}\n', encoding="utf-8")
            self.assert_value(self.record(self.tool(self.compiler(), ["--interpret", "--json", str(file)])), 42, "i32")

    def test_later_module_failure_keeps_prior_tu_ownership_and_names_real_source(self) -> None:
        with tempfile.TemporaryDirectory(prefix="cxc-later-module-") as directory:
            cwd = Path(directory)
            (cwd / "main.cpp").write_text("int main(){return 42;}\n", encoding="utf-8")
            (cwd / "library.cppm").write_text("export module local.library;\n", encoding="utf-8")
            record = self.record(self.tool(self.compiler(),
                ["--interpret", "--json", "main.cpp", "library.cppm"], cwd=cwd), False)
            self.assertEqual(record["error"]["phase"], "module")
            self.assertEqual(record["error"]["translationUnit"], "library.cppm")
            self.assertEqual({item.name for item in cwd.iterdir()}, {"main.cpp", "library.cppm"})

    def test_real_sdk_header_multitu_packet_application(self) -> None:
        root = Path(__file__).parents[2]
        args = ["--interpret", "--json", "-I", str(root / "sdk/runtime/include"),
                "-I", str(root / "sdk/examples/interpreter-packet"),
                str(root / "sdk/examples/interpreter-packet/main.c"),
                str(root / "sdk/examples/interpreter-packet/packet.c")]
        record = self.record(self.tool(self.compiler(), args))
        self.assert_value(record, 42, "i32")
        self.assertEqual(record["stdout"], "packet sum = 42\n")
        denied = self.record(self.tool(self.compiler(), [*args, "--interpret-entry=read_packet"]), False)
        self.assertEqual(denied["error"]["code"], "unsupported")

    def test_driver_repl_uses_real_component_without_compilation(self) -> None:
        result = self.tool(self.compiler(), ["repl", "--jsonl", "--eval", "6 * 7"])
        self.assert_value(self.record(result), 42)


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--interpreter", required=True, metavar="PATH")
    parser.add_argument("--repl", required=True, metavar="PATH")
    parser.add_argument("--cxc", metavar="PATH", help="optional local CXC driver integration cases")
    options = parser.parse_args(argv)
    CliTests.interpreter = str(Path(options.interpreter).resolve())
    CliTests.repl = str(Path(options.repl).resolve())
    CliTests.cxc = str(Path(options.cxc).resolve()) if options.cxc else None
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(CliTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    return 0 if result.wasSuccessful() else 1


if __name__ == "__main__":
    raise SystemExit(main())

