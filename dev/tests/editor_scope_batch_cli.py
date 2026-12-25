"""CXC native source-only test fixtures for editor facts."""
import json
from pathlib import Path
import subprocess
import tempfile
import sys
import unittest


class NativeEditorFacts(unittest.TestCase):
    compiler = None

    def source_report(self, source_text, headers=None):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "identifiers.cpp"
            output = root / "editor.json"
            source.write_bytes(source_text.encode("utf-8"))
            images = {source.name: source_text.encode("utf-8")}
            for name, contents in (headers or {}).items():
                (root / name).write_bytes(contents.encode("utf-8"))
                images[name] = contents.encode("utf-8")
            process = subprocess.run(
                [self.compiler, "emit", "editor-facts", "--backend=native", 
                 "--compile-device=cpu", str(source), "-o", str(output)],
                cwd=root, capture_output=True, text=True, check=False,
            )
            self.assertEqual(process.returncode, 0, process.stderr)
            return json.loads(output.read_text(encoding="utf-8")), images

    def report(self, device):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "scope.cpp"
            output = root / "editor.json"
            source.write_text(
                "[[nodiscard]] int result(int amount) { return amount; }\n"
                "int main() { int local = 4; result(local); return 0; }\n",
                encoding="utf-8",
            )
            process = subprocess.run(
                [self.compiler, "emit", "editor-facts", "--backend=native", 
                 "--compile-device=" + device, str(source), "-o", str(output)],
                cwd=root, capture_output=True, text=True, check=False,
            )
            self.assertEqual(process.returncode, 0, process.stderr)
            return json.loads(output.read_text(encoding="utf-8"))

    def test_cpu_scope_and_selected_call(self):
        report = self.report("cpu")
        self.assertEqual(report["format"], "cxc.editor-facts.v1")
        batch = report["scopeLookups"]
        self.assertEqual((batch["status"], batch["device"]), ("computed", "cpu"))
        self.assertTrue(any(row["name"] == "local" for row in batch["rows"]))
        calls = [row for row in report["observations"]
                 if row.get("ignoredResult", {}).get("nodiscard")]
        self.assertEqual(len(calls), 1)
        self.assertTrue(calls[0]["callContext"]["arityKnown"])
        self.assertEqual(calls[0]["callContext"]["parameters"][0]["name"], "amount")

    def test_native_type_contexts(self):
        report = self.report("cpu")
        rows = [row for row in report["observations"] if row.get("expected")]
        contexts = {row.get("expectedContext") for row in rows}
        self.assertTrue({"initializer", "call-argument", "return-value"}.issubset(contexts))
        arguments = [row for row in rows if row.get("expectedContext") == "call-argument"]
        self.assertTrue(any(row.get("declared") == row.get("expected") for row in arguments))

    def test_auto_material(self):
        report = self.report("auto")
        self.assertEqual(report["scopeLookups"]["status"], "computed")
        self.assertIn(report["scopeLookups"]["device"], ("cpu", "gpu"))

    def test_written_identifier_ranges_use_original_bytes(self):
        source = (
            '#include "owned.hpp"\n'
            "using Number = int;\n"
            "int result(int amount) { return amount; }\n"
            "int main() { Record record; record.value = 4; "
            "Number local = record.value; return result(local); }\n"
        )
        report, images = self.source_report(source, {"owned.hpp": "struct Record { int value; };\n"})
        ranged = [row for row in report["observations"] if row.get("extent") == "byte-range"]
        self.assertTrue(ranged)
        spellings = set()
        for row in ranged:
            span = row["range"]
            image = images[Path(span["file"]).name]
            self.assertLess(span["beginByte"], span["endByte"])
            spelling = image[span["beginByte"]:span["endByte"]].decode("utf-8")
            spellings.add(spelling)
            self.assertTrue(spelling.isidentifier(), spelling)
        self.assertTrue({"result", "Number", "record", "value", "local"}.issubset(spellings))
        self.assertTrue(any(Path(row["range"]["file"]).name == "owned.hpp" for row in ranged))
        declarations = [row for row in ranged if row.get("declared") is not None]
        local = source.encode("utf-8").index(b"local")
        self.assertTrue(any(row["range"]["beginByte"] == local for row in declarations))

    def test_macro_names_and_line_mapped_cpp2_material_stay_points(self):
        source = (
            "#define SAME SAME\n"
            "#define ID(x) x\n"
            "int SAME; int ID(argument);\n"
            '#line 101 "original.cpp2"\n'
            "int generated;\n"
            "int main() { return generated; }\n"
        )
        report, _ = self.source_report(source)
        rows = report["observations"]
        self.assertTrue(any(row["file"] == "original.cpp2" and row["line"] == 101 for row in rows))
        for row in rows:
            if row["file"] == "original.cpp2" or row["line"] == 3:
                self.assertEqual(row.get("extent"), "point")
                self.assertNotIn("range", row)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python editor_scope_batch_cli.py CXC")
    NativeEditorFacts.compiler = str(Path(sys.argv[1]).resolve())
    unittest.main(argv=[sys.argv[0]])
