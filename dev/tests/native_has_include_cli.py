# SPDX-License-Identifier: Apache-2.0
"""Native header existence probes: real search paths and controlling expressions."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        includes = d / 'headers'
        includes.mkdir()
        (includes / 'present.hpp').write_text('#error "probe must not include this header"\n', encoding='ascii')
        (d / 'local.hpp').write_text('#error "probe must not include this header"\n', encoding='ascii')
        source = d / 'probe.cpp'
        source.write_text("""
#define TEST_HOSTED 1
#define PRESENT_NAME <present.hpp>
#define LOCAL_NAME "local.hpp"
#if !defined(__has_include)
#error "header probe should be available"
#endif
#if TEST_HOSTED || __has_include(<present.hpp>)
int hosted_or_present;
#endif
#if !__has_include(PRESENT_NAME) || !__has_include(LOCAL_NAME)
#error "computed present headers are incorrectly reported absent"
#endif
#if __has_include(<cxc_absent_probe_test_header.hpp>) || __has_include("cxc_absent_probe_test_header.hpp")
#error "an absent header is incorrectly reported present"
#endif
#if TEST_HOSTED || __has_include(<cxc_absent_probe_test_header.hpp>)
int hosted_or_absent;
#endif
#if 0 && __has_include(<present.hpp>)
#error "false branch unexpectedly taken"
#endif
#if __has_include(<present.hpp>) && !__has_include(<cxc_absent_probe_test_header.hpp>)
int present_and_not_absent;
#endif
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu',
                   '-I' + str(includes)]
        for standard in ('c++17', 'c++23'):
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=' + standard, str(source)],
                                    text=True, capture_output=True)
            assert result.returncode == 0, result.stderr
            names = {e.get('name') for e in json.loads(result.stdout)['entities']}
            assert {'hosted_or_present', 'hosted_or_absent', 'present_and_not_absent'} <= names
        source.write_text('#if 1 || __has_include(123)\nint x;\n#endif\n', encoding='ascii')
        invalid = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=c++23', str(source)],
                                 text=True, capture_output=True)
        assert invalid.returncode != 0 and 'expected a header name' in invalid.stderr


if __name__ == '__main__':
    main()
