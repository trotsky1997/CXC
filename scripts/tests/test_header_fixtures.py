#!/usr/bin/env python3
"""Validate portable header payload IDs and owned literal-name materialization."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
PERL = shutil.which("perl")


@unittest.skipUnless(PERL, "Perl is required by the existing maintainer harness")
class HeaderFixtures(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="cppgm-header-fixture-test-")
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)
        self.base = self.folder / "case"
        self.base.with_suffix(".t").write_text("int main(void){return 0;}\n")
        self.base.with_suffix(".c-standard").write_text("c17\n")
        self.payload = self.folder / "payload.h"
        self.payload.write_bytes(b"// exact bytes\r\n#define VALUE 7\n")

    def invoke(self, metadata=None, body=None):
        if metadata is not None:
            self.base.with_suffix(".header-fixtures").write_text(metadata)
        code = body or r'''
my $base = $ARGV[0];
my $restriction = CppgmTestPlatform::header_fixture_restriction($base);
my @args = $restriction eq '' ? CppgmBatchWorker::source_args_for("$base.t") : ();
my %result = (reason => $restriction, args => \@args);
if (@args > 1 && $args[-2] eq '-I') {
  my $directory = $args[-1];
  my @again = CppgmTestPlatform::header_fixture_args_for($base);
  $result{sameDirectory} = ($again[-1] eq $directory ? 1 : 0);
  $result{directory} = $directory;
  opendir(my $listing, $directory) or die $!;
  my %payloads;
  for my $name (sort grep { $_ ne '.' && $_ ne '..' } readdir($listing)) {
    open(my $input, '<:raw', "$directory/$name") or die $!;
    local $/;
    my $bytes = <$input> // '';
    $payloads{$name} = unpack('H*', $bytes);
    close($input);
  }
  closedir($listing);
  $result{payloads} = \%payloads;
}
print JSON::PP->new->canonical->encode(\%result);
'''
        env = dict(os.environ, TMPDIR=str(self.folder))
        return subprocess.run([PERL, "-I", str(ROOT / "scripts"), "-MCppgmBatchWorker",
                               "-MCppgmTestPlatform", "-MJSON::PP", "-e", code,
                               str(self.base)], env=env, capture_output=True,
                              text=True, errors="replace", timeout=30)

    def test_no_sidecar_preserves_language_args(self):
        p = self.invoke()
        self.assertEqual(p.returncode, 0, p.stderr)
        self.assertEqual(json.loads(p.stdout)["args"], ["-std=c17"])

    def test_materializes_written_names_and_exact_bytes(self):
        p = self.invoke("payload.h\tc-include\\utils.h\npayload.h\tc-include\\u00e9.h\n")
        self.assertEqual(p.returncode, 0, p.stderr)
        row = json.loads(p.stdout)
        if row["reason"]:
            self.assertIn("literal backslash", row["reason"])
            self.skipTest(row["reason"])
        self.assertEqual(row["args"][:2], ["-std=c17", "-I"])
        self.assertEqual(row["sameDirectory"], 1)
        self.assertEqual(row["payloads"], {"c-include\\utils.h": self.payload.read_bytes().hex(),
                                           "c-include\\u00e9.h": self.payload.read_bytes().hex()})
        self.assertFalse(Path(row["directory"]).exists(), "owned temporary fixture tree was not cleaned")

    def test_invalid_metadata_is_not_silently_ignored(self):
        if os.name == "nt":
            self.skipTest("native Windows reports this filename capability unsupported")
        for text, reason in (("payload.h\tx\\a.h\npayload.h\tx\\a.h\n", "duplicate"),
                             ("missing.h\tx\\a.h\n", "missing"),
                             ("../payload.h\tx\\a.h\n", "invalid portable"),
                             ("payload.h\tx/a.h\n", "literal-backslash"),
                             ("payload.h\tx\\a.h\textra\n", "expected a portable"),
                             ("# empty manifest\n", "no header fixtures")):
            with self.subTest(text=text):
                p = self.invoke(text)
                self.assertNotEqual(p.returncode, 0)
                self.assertIn(reason, p.stderr)

    def test_selection_retains_case_when_supported(self):
        p = self.invoke("payload.h\tx\\a.h\n", r'''
my @selected = CppgmTestPlatform::select_tests("$ARGV[0].t");
print JSON::PP->new->canonical->encode(\@selected);
''')
        self.assertEqual(p.returncode, 0, p.stderr)
        if os.name == "nt":
            self.assertEqual(json.loads(p.stdout), [])
            self.assertIn("literal backslash", p.stderr)
        else:
            self.assertEqual(json.loads(p.stdout), [str(self.base) + ".t"])


if __name__ == "__main__":
    unittest.main()
