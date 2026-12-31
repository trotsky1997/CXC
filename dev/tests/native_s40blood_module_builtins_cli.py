#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""A lazy builtin first used in a module must survive into other units."""

import argparse
import json
import signal
import subprocess

from native_s40_check import NativeCheck, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--runner")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    work = check.work

    def write(name, text):
        path = work / name
        path.write_text(text)
        return path

    provider = write("bits.cppm", """export module bits;
extern "C++" {
inline int local_bits(unsigned x) {
    if (!x) __builtin_trap();
    return __builtin_popcount(x);
}
}
export extern "C++" { inline int count_bits(unsigned x) { return local_bits(x); } }
""")
    bmi = work / "bits.bmi"
    receipt = work / "bits.module.json"
    obj = check.compile_source(provider, flags=["--module-ordinary", "--module-provider=bits",
                               f"--module-bmi={bmi}", f"--module-facts={receipt}"])
    exports = json.loads(receipt.read_text())["exports"]
    require([entry["name"] for entry in exports] == ["count_bits"], exports)
    flags = ["--module-ordinary", f"--module-import=bits={bmi}"]
    consumer = write("client.cpp", """#include <cassert>
#include <deque>
import bits;
int main(int argc, char**) {
    assert(argc == 1);
    int input[] = {count_bits(15), __builtin_popcount(3u)};
    std::deque<int> values;
    values.insert(values.cend(), input, input + 2);
    return values[0] * 10 + values[1];
}
""")
    headers = check.sysroot / "usr/lib/cxc"
    client = check.compile_source(consumer, external_inputs=[provider, bmi],
                                  required=[headers / "freestanding-output/include/cx/native_assert.hpp",
                                            headers / "freestanding-memory/include/deque"],
                                  flags=[*flags, f"--module-import-facts={work / 'client.module.json'}"])
    check.link_and_run("bits", [obj, client])
    # The failed assertion must still emit its diagnostic and terminate.
    result = subprocess.run([*check.runner, work / "bits.app", "extra"], cwd=work, env=check.env,
                            capture_output=True, timeout=20)
    (work / "failure.json").write_text(json.dumps({
        "rc": result.returncode, "stderr": result.stderr.decode(errors="replace")}) + "\n")
    require(result.returncode in (-signal.SIGILL, 128 + signal.SIGILL) and not result.stdout and
            f"assertion failed: argc == 1 at {consumer}:5 in main\n".encode() in result.stderr, result)
    print("assertion diagnostic and SIGILL")
    hidden = write("hidden.cpp", "import bits; int probe() { return local_bits(7); }\n")
    check.reject_semantic(hidden, "undeclared function name",
                          flags=[*flags, f"--module-import-facts={work / 'hidden.module.json'}"])


if __name__ == "__main__":
    main()
