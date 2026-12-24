# SPDX-License-Identifier: Apache-2.0
"""Exercise narrow character literals through the real CXC REPL."""

import argparse
import json
from pathlib import Path
import subprocess
import unittest


REPL = None


def invoke(executable, arguments, source=None):
    result = subprocess.run([str(executable), "--jsonl", *arguments],
                            input=source, capture_output=True, text=True,
                            encoding="utf-8", timeout=20)
    records = [json.loads(line) for line in result.stdout.splitlines() if line]
    return result, records


class CharacterLiteralTests(unittest.TestCase):
    def assert_eval_value(self, expression, expected):
        result, records = invoke(REPL, ["--eval", expression])
        self.assertEqual(result.returncode, 0, (result.stderr, records))
        self.assertTrue(records, result.stderr)
        self.assertTrue(all(row["ok"] for row in records), records)
        self.assertEqual(records[-1]["value"], expected, records)

    def test_ordinary_character_arithmetic(self):
        self.assert_eval_value("'A' + 1", 66)

    def test_ascii_hex_escape(self):
        self.assert_eval_value(r"'\x41' + 1", 66)

    def test_newline_escape(self):
        self.assert_eval_value(r"'\n' + 1", 11)

    def test_apostrophe_escape(self):
        self.assert_eval_value(r"'\'' + 1", 40)

    def test_stdin_script(self):
        script = r"""char letter = 'A';
int next_code(char ch) { return ch + 1; }
letter + 1;
next_code('\n');
next_code('\'');
"""
        result, records = invoke(REPL, ["--script", "-"], script)
        self.assertEqual(result.returncode, 0, (result.stderr, records))
        self.assertTrue(records, result.stderr)
        self.assertTrue(all(row["ok"] for row in records), records)
        values = [row["value"] for row in records
                  if type(row.get("value")) in (int, float)]
        self.assertEqual(values[-3:], [66, 11, 40], records)

    def test_unsupported_literals_fail(self):
        for expression in ("'ab'", "L'A'"):
            with self.subTest(expression=expression):
                result, records = invoke(REPL, ["--eval", expression])
                self.assertNotEqual(result.returncode, 0, (result.stderr, records))
                errors = [row for row in records if not row["ok"]]
                self.assertTrue(errors, (result.stderr, records))
                self.assertTrue(any(row.get("kind") == "error" and row.get("error")
                                    for row in errors), records)


def main():
    global REPL
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repl", type=Path, required=True)
    REPL = parser.parse_args().repl.resolve()
    unittest.main(argv=[__file__])


if __name__ == "__main__":
    main()
