# SPDX-License-Identifier: Apache-2.0
"""Acceptance contract for C++23 consteval branches and immediate context."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    parser.add_argument('--elf-host-linker', type=Path, required=True)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        directory = Path(tmp)
        positive = directory / 'positive.cpp'
        positive.write_text("""
consteval int immediate(int x) { return x + 10; }
constexpr int primary(int x) {
    if consteval { return immediate(x); }
    else { return x + 20; }
}
constexpr int negated(int x) {
    if ! consteval { return x + 30; }
    else { return immediate(x) + 40; }
}
static_assert(primary(1) == 11);
static_assert(negated(2) == 52);
extern "C" int test_if_consteval(int x, int y) { return primary(x) + negated(y); }
""", encoding='ascii')
        profile = [str(args.compiler.resolve()), '--backend=native', '-std=c++23',
                   '--compile-device=cpu']
        obj = directory / 'positive.o'
        run = subprocess.run(profile + ['--target=linux', '-c', str(positive), '-o', str(obj)],
                             text=True, capture_output=True)
        assert run.returncode == 0, run.stderr + run.stdout
        consumer = directory / 'consumer.cpp'
        consumer.write_text('extern "C" int test_if_consteval(int, int);\n'
                            'int main() { return test_if_consteval(3, 4) == 57 ? 0 : 1; }\n',
                            encoding='ascii')
        executable = directory / 'consumer'
        subprocess.run([str(args.elf_host_linker.resolve()), str(consumer), str(obj),
                        '-o', str(executable)], check=True, timeout=60)
        subprocess.run([str(executable)], check=True, timeout=20)
        cases = {
            'non_compound': 'int f(){ if consteval return 1; else {return 2;} }',
            'invalid_consteval_call': '''
consteval int immediate(int x) { return x; }
constexpr int f(int x) {
    if consteval { return x; }
    else { return immediate(x); }
}''',
            'invalid_negated_call': '''
consteval int immediate(int x) { return x; }
constexpr int f(int x) {
    if ! consteval { return immediate(x); }
    else { return x; }
}''',
            'goto_into_arm': 'int f(){ goto target; if consteval { target: return 1; } return 2; }',
            'goto_out_of_arm': 'int f(){ if ! consteval { goto target; } target: return 2; }',
            'case_into_arm': 'int f(int x){ switch(x){ if consteval { case 1: return 1; } } return 2; }',
            'both_branches_checked': '''
constexpr int f(int x) {
    if consteval { return x; }
    else { return unknown_name; }
}''',
        }
        for name, text in cases.items():
            source = directory / (name + '.cpp')
            source.write_text(text, encoding='ascii')
            invalid = subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(source)],
                                     text=True, capture_output=True)
            assert invalid.returncode != 0, (name, invalid.stdout)


if __name__ == '__main__':
    main()
