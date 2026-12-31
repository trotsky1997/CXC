#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check source-backed module replay across per-package macro environments."""
import argparse
import json
from native_s40_check import NativeCheck, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--directory", required=True)
    parser.add_argument("--runner")
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    work = check.work
    check.base += ["-nostdinc", "-nostdinc++"]

    def write(name, text):
        p = work / name
        p.write_text(text)
        return p

    # Both branches have the same token spelling. Choosing a different
    # branch still changes the physical location in the header.
    header = write("box.hpp", """#pragma once
namespace sample {
#if defined(OTHER_POSITION)
inline constexpr int implicit_extent = 2;
#else
inline constexpr int implicit_extent = 2;
#endif
#ifndef VALUE
#define VALUE 42
#endif
template<int N> concept Bounded = (N <= implicit_extent);
template<int N> struct Box {
    int value = 0;
    Box() requires (N == implicit_extent || N == 0) = default;
    int rank() const requires Bounded<N> { return 1; }
    int rank() const requires Bounded<N> && (N != 0) { return 2; }
    template<class U> explicit(N != implicit_extent) Box(U n) : value(n) {}
    int read() const { return value + VALUE; }
};
}
""")
    base = write("base.cppm", """module;
#include "box.hpp"
export module base;
export namespace sample { using ::sample::Box; }
""")
    provider = ["--module-provider=base", f"--module-bmi={work / 'base.bmi'}",
                f"--module-facts={work / 'base.module.json'}"]
    obj = check.compile_source(base, flags=["--module-ordinary", *provider, "-DUNUSED_PROVIDER_SETTING=1", "-UUNUSED_ALIAS"],
                               external_inputs=[header])
    edge = f"--module-import=base={work / 'base.bmi'}"
    bridge = write("bridge.cppm", "export module bridge; export import base;\n")
    bridge_obj = check.compile_source(bridge, flags=["--module-ordinary", edge, "--module-provider=bridge",
                                     f"--module-bmi={work / 'bridge.bmi'}",
                                     f"--module-facts={work / 'bridge.module.json'}"],
                                     external_inputs=[base, header, work / "base.bmi"])
    client = write("client.cpp", """import bridge;
int main() {
    sample::Box<2> normal;
    sample::Box<0> zero;
    sample::Box<2> x = 0;
    sample::Box<3> y(0);
    if (normal.rank() != 2 || zero.rank() != 1) return 1;
    return x.read() + y.value;
}
""")
    use = f"--module-import=bridge={work / 'bridge.bmi'}"
    consumer = check.compile_source(client, flags=["--module-ordinary", use, "-DCLIENT_ONLY=0",
                                   f"--module-import-facts={work / 'client.module.json'}"],
                                   external_inputs=[base, header, bridge, work / "bridge.bmi"])
    check.link_and_run("replay", [obj, bridge_obj, consumer])

    def reject(label, source, reason, *flags):
        out = work / (label + ".o")
        deps = work / (label + ".deps.json")
        facts = work / (label + ".module.json")
        diag = work / (label + ".diag.json")
        result = check.run(label, [*check.base, "--module-ordinary", use, *flags, f"--module-import-facts={facts}",
                                  f"--dependency-facts={deps}", f"--diagnostic-facts={diag}",
                                  "-c", source, "-o", out], expected=1)
        message = result.stderr.decode(errors="replace")
        d = json.loads(diag.read_bytes())
        require(reason in message and d["source"] == str(source) and d["complete"] and not d["accepted"]
                and d["diagnosticCount"] and reason in d["diagnostics"][0]["message"]
                and not any(p.exists() for p in (out, deps, facts)), message)
        print(label, "rejected", flush=True)

    reject("hidden", write("hidden.cpp", "import bridge; int x = sample::implicit_extent;\n"), "undeclared name")
    reject("explicit", write("explicit.cpp", "import bridge; sample::Box<3> x = 1;\n"), "no viable function for the call")
    reject("default", write("default.cpp", "import bridge; sample::Box<3> x;\n"), "no default constructor for the class")
    mismatch = "ordinary module source differs from its typed interface"
    reject("changed_value", client, mismatch, "-DVALUE=41")
    reject("same_tokens_elsewhere", client, mismatch, "-DOTHER_POSITION=1")


if __name__ == "__main__":
    main()
