import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = Path(__file__).resolve().parent / "fixtures" / "interpreter" / "globals.cpp"


class InterpreterGlobalsCliTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cxc = os.environ.get("CXC") or os.environ.get("CXC_EXE")
        cls.interpreter = os.environ.get("CXC_INTERPRETER") or os.environ.get("INTERPRETER_EXE")
        if not cls.cxc or not cls.interpreter:
            raise unittest.SkipTest("set CXC and CXC_INTERPRETER to explicit executable paths")
        cls.cxc = str(Path(cls.cxc).resolve())
        cls.interpreter = str(Path(cls.interpreter).resolve())

    def invoke(self, source):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "case.cpp"
            path.write_text(source, encoding="utf-8")
            return subprocess.run(
                [self.cxc, "--interpreter", self.interpreter, str(path)],
                text=True, encoding="utf-8", capture_output=True, check=False,
            )

    def test_initialized_globals_pointers_and_call(self):
        result = self.invoke(FIXTURE.read_text(encoding="utf-8"))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout, "global text\n")

    def test_runtime_error_is_json_on_stdout(self):
        result = self.invoke("int main() { int *p = 0; return *p; }\n")
        self.assertNotEqual(result.returncode, 0)
        payload = json.loads(result.stdout)
        self.assertIsInstance(payload, dict)
        self.assertTrue(any(k in payload for k in ("error", "message", "code")))


if __name__ == "__main__":
    unittest.main()
