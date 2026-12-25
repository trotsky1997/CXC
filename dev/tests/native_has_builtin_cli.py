# SPDX-License-Identifier: Apache-2.0
"""Verify native builtin probing for the constant-evaluation intrinsic."""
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
        source = Path(tmp) / 'probe.cpp'
        source.write_text("""
#if !defined(__has_builtin)
#error "native __has_builtin must be defined"
#endif
#if __cplusplus >= 201103L && __has_builtin(__builtin_is_constant_evaluated)
constexpr bool native_constant_query() { return __builtin_is_constant_evaluated(); }
static_assert(native_constant_query());
bool native_runtime_query() { return __builtin_is_constant_evaluated(); }
#else
#error "native constant-evaluation intrinsic must be reported"
#endif
#if __has_builtin(__builtin_cxc_absent_probe_for_test)
#error "unknown builtin must not be reported"
#endif
""", encoding='ascii')
        run = subprocess.run(
            [str(args.compiler.resolve()), "emit", "editor-facts", '--backend=native', '-std=c++29',
             '--compile-device=cpu',  str(source)],
            text=True, stdout=subprocess.PIPE)
        if run.returncode:
            raise SystemExit(run.returncode)
        facts = json.loads(run.stdout)
        assert facts['format'] == 'cxc.editor-facts.v1'
        names = {entry.get('name') for entry in facts['entities']}
        assert {'native_constant_query', 'native_runtime_query'} <= names, names


if __name__ == '__main__':
    main()
