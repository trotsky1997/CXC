"""Source-only CLI tests. Usage: python gpu_stage_link_cli.py STAGE_EXECUTABLE"""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class LinkSymbolsCLI(unittest.TestCase):
    executable = None

    def invoke(self, source, device='cpu', stage='link-symbols'):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'symbols.txt'
            path.write_bytes(source.encode('utf-8'))
            process = subprocess.run(
                [self.executable, stage, '--device', device, str(path)],
                capture_output=True, text=True, check=False,
            )
        self.assertTrue(process.stdout, process.stderr)
        document = json.loads(process.stdout)
        self.assertEqual(document['schema'], 'cxc.gpu-stage.v1')
        self.assertEqual(document['stage'], stage)
        self.assertEqual(document['requested'], device)
        return process.returncode, document

    def test_resolution_and_mapping(self):
        code, doc = self.invoke(
            '# name object symbol binding weak-reference size alignment\n'
            '42 8 90 weak 0 0 1\n'
            '42 3 11 strong 0 0 1 # preferred\n'
            '7 4 20 common 0 12 4\n'
            '7 5 21 common 0 8 16\n'
            '9 6 22 undefined 1 0 1\n'
            '10 6 23 undefined 0 0 1\n'
            '11 7 24 strong 0 0 1\n'
            '11 8 25 strong 0 0 1\n'
            '12 9 26 weak 0 0 1\n'
        )
        self.assertEqual(code, 0)
        self.assertTrue(doc['ok'])
        self.assertEqual(doc['device'], 'cpu')
        self.assertEqual(len(doc['candidates']), 9)
        self.assertEqual(doc['candidates'][1], {
            'index': 1, 'nameId': 42, 'objectId': 3, 'symbolId': 11,
            'binding': 'strong', 'weakReference': False, 'size': 0, 'alignment': 1,
        })
        results = {r['nameId']: r for r in doc['results']}
        self.assertEqual(list(results), [42, 7, 9, 10, 11, 12])
        self.assertEqual(results[42]['state'], 'strong')
        self.assertEqual(results[42]['selected'], 1)
        self.assertEqual(results[7]['state'], 'common')
        self.assertEqual(results[7]['selected'], 2)
        self.assertEqual(results[7]['commonSize'], 12)
        self.assertEqual(results[7]['commonAlignment'], 16)
        self.assertEqual(results[9]['state'], 'unresolved-weak')
        self.assertTrue(results[9]['explicitZero'])
        self.assertIsNone(results[9]['selected'])
        self.assertEqual(results[10]['state'], 'unresolved-strong')
        self.assertFalse(results[10]['explicitZero'])
        self.assertIsNone(results[10]['selected'])
        self.assertEqual(results[11]['state'], 'conflict')
        self.assertEqual(results[11]['selected'], 6)
        self.assertEqual(results[11]['conflicting'], 7)
        self.assertEqual(results[12]['state'], 'weak')
        self.assertEqual(results[12]['selected'], 8)
        self.assertIsNone(results[12]['conflicting'])

    def test_empty_and_comments(self):
        code, doc = self.invoke('\r\n # comment\r\n\t')
        self.assertEqual(code, 0)
        self.assertEqual(doc['candidates'], [])
        self.assertEqual(doc['results'], [])

    def test_decimal_limits(self):
        code, doc = self.invoke('4294967295 0 1 common 0 18446744073709551615 9223372036854775808\r\n')
        self.assertEqual(code, 0)
        self.assertEqual(doc['results'][0]['commonSize'], 2**64 - 1)
        self.assertEqual(doc['results'][0]['commonAlignment'], 2**63)

    def test_malformed_rows(self):
        rows = [
            '1 2 3 strong 0 1',
            '1 2 3 strong 0 1 1 extra',
            '-1 2 3 strong 0 1 1',
            '+1 2 3 strong 0 1 1',
            '0x10 2 3 strong 0 1 1',
            '4294967296 2 3 strong 0 1 1',
            '1 2 3 unknown 0 1 1',
            '1 2 3 undefined 2 1 1',
            '1 2 3 undefined 01 1 1',
            '1 2 3 strong 0 18446744073709551616 1',
            '1 2 3 common 0 1 0',
            '1 2 3 common 0 1 3',
            '1 2 3 weak 0 1x 1',
        ]
        for row in rows:
            with self.subTest(row=row):
                code, doc = self.invoke('# header\n1 1 1 strong 0 0 1\n' + row)
                self.assertNotEqual(code, 0)
                self.assertFalse(doc['ok'])
                self.assertIn('line 3:', doc['error'])
                self.assertNotIn('results', doc)

    def test_object_origins(self):
        code, doc = self.invoke(
            '3\n'
            '17 object 0 0 1 1\n41\n8 100 weak 0 0 1 section 41\n'
            '29 archive 2 1 1 1\n73\n3 100 strong 0 0 1 section 73\n'
            '30 archive 3 0 1 1\n90\n5 100 strong 0 0 1 section 90\n',
            stage='link-object-symbols')
        self.assertEqual(code, 0)
        self.assertEqual(len(doc['origins']), 2)
        self.assertEqual(doc['origins'][1]['memberId'], 2)
        self.assertEqual(doc['origins'][1]['sectionId'], 73)
        self.assertEqual(doc['results'][0]['selected'], 1)

    def test_archive_extraction_plan(self):
        code, doc = self.invoke(
            '3\n'
            '10 object 0 0 0 1\n1 100 undefined 0 0 1 none 0\n'
            '20 archive 1 0 1 2\n41\n2 100 strong 0 0 1 section 41\n3 200 undefined 0 0 1 none 0\n'
            '30 archive 2 0 1 1\n73\n4 200 strong 0 0 1 section 73\n'
            '1\n2 1 2\n1\nsequence 2 object 0 archive 0\n',
            stage='link-archive-plan')
        self.assertEqual(code, 0)
        self.assertEqual(doc['includedObjects'], [10, 20, 30])
        self.assertEqual([row['triggerNameId'] for row in doc['extractions']], [100, 200])
        self.assertEqual(doc['results'][1]['state'], 'strong')

    def test_auto_device(self):
        code, doc = self.invoke('1 2 3 strong 0 0 1\n', 'auto')
        self.assertEqual(code, 0)
        self.assertIn(doc['device'], ('cpu', 'gpu'))
        self.assertEqual(doc['results'][0]['state'], 'strong')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: python gpu_stage_link_cli.py STAGE_EXECUTABLE')
    LinkSymbolsCLI.executable = str(Path(sys.argv[1]).resolve())
    unittest.main(argv=[sys.argv[0]])
