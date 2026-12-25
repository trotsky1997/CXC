# SPDX-License-Identifier: Apache-2.0
"""Explicit native Linux POSIX SDK header profile; no synthetic declarations."""
import argparse
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', required=True, type=Path)
    parser.add_argument('--sdk-include', required=True, type=Path,
                        help='Actual SDK usr/include directory containing pthread.h and features.h')
    parser.add_argument('--include', action='append', default=[], type=Path,
                        help='Additional actual SDK include directory (repeatable)')
    args = parser.parse_args()
    for header in ('pthread.h', 'features.h'):
        if not (args.sdk_include / header).is_file():
            parser.error(f'actual SDK {header} is required')
    profile = [str(args.compiler.resolve()), '--backend=native', '--compile-device=cpu', '--target=linux',
               '-std=c++29', *('-I' + str(p.resolve()) for p in args.include),
               '-I' + str(args.sdk_include.resolve())]
    with TemporaryDirectory() as tmp:
        d = Path(tmp)
        source = d / 'pthread-probe.cpp'
        source.write_text("""
#include <pthread.h>
#if !defined(__USE_XOPEN2K)
#error "timed mutex lock declarations not exposed"
#endif
using timed_lock = int (*)(pthread_mutex_t*, const struct timespec*);
timed_lock sdk_timed_lock_address(){return &pthread_mutex_timedlock;}
""", encoding='ascii')
        # No call is executed. The header must actually declare the
        # function, and the function pointer type is checked by CXC.
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-D_POSIX_C_SOURCE=200809L', str(source)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout
        assert any(e.get('name') == 'sdk_timed_lock_address'
                   for e in json.loads(result.stdout)['entities'])
        # The unconfigured native route must keep its existing feature
        # behavior. Explicit old feature levels and command-line undef
        # must not silently receive the POSIX 2008 opt-in.
        for flags in ([], ['-D_POSIX_C_SOURCE=199506L'],
                      ['-D_POSIX_C_SOURCE=200809L', '-U_POSIX_C_SOURCE']):
            result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], *flags, str(source)],
                                    text=True, capture_output=True)
            assert result.returncode != 0 and 'timed mutex lock declarations not exposed' in result.stderr, (
                flags, result.stdout, result.stderr)
        # An alternate explicit X/Open feature selection is independent
        # of the POSIX-profile fixture flag.
        result = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-D_XOPEN_SOURCE=600', str(source)],
                                text=True, capture_output=True)
        assert result.returncode == 0, result.stderr + result.stdout


if __name__ == '__main__':
    main()
