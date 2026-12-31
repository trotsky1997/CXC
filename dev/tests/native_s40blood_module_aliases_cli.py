#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Round-trip exported alias templates with private targets and a friend redeclaration."""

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
    check.base += ["-nostdinc", "-nostdinc++"]
    work = check.work

    def write(name, text):
        path = work / name
        path.write_text(text)
        return path

    def provider(name, source, inputs=(), imports=()):
        receipt = work / (name + ".module.json")
        flags = ["--module-ordinary", *imports, f"--module-provider={name}",
                 f"--module-bmi={work / (name + '.bmi')}", f"--module-facts={receipt}"]
        obj = check.compile_source(source, flags=flags, external_inputs=inputs)
        facts = json.loads(receipt.read_text())
        exports = facts["exports"]
        require(facts["accepted"] and facts["validatedBmi"] and facts["module"] == name and
                facts["exportedNames"] == 2 and len(exports) == 2 and
                {entry["name"] for entry in exports} == {"api::Named", "api::Result"} and
                all(entry["kind"] == "alias" and entry["type"] for entry in exports), facts)
        return obj, exports

    base = write("base.cppm", """export module base;
extern "C++" {
namespace api {
template<class> class Visitor;
template<class T> struct Box {
    template<class> friend class Visitor;
    T value;
};
template<class T> class Visitor {};
template<class T> using Private = Box<T>;
struct Error {};
template<class, class> struct Reply { int code; };
}
}
export extern "C++" {
namespace api {
template<class T> using Named = Box<T>;
template<class T> using Result = Reply<T, Error>;
}
}
""")
    obj, exports = provider("base", base)
    bridge = write("bridge.cppm", "export module bridge; export import base;\n")
    bridge_obj, forwarded = provider("bridge", bridge, [base, work / "base.bmi"],
                                     [f"--module-import=base={work / 'base.bmi'}"])
    require(exports == forwarded and all(entry["file"] == str(base) for entry in forwarded), forwarded)
    flags = ["--module-ordinary", f"--module-import=bridge={work / 'bridge.bmi'}"]
    client = write("client.cpp", """import bridge;
template<class T> struct Holder { T element; };
int main() {
    using namespace api;
    Holder<Named<int>> row{{40}};
    api::Result<void> result{2};
    return row.element.value + result.code;
}
""")
    client_obj = check.compile_source(client, external_inputs=[base, bridge, work / "bridge.bmi"],
                                      flags=[*flags, f"--module-import-facts={work / 'client.module.json'}"])
    check.link_and_run("aliases", [obj, bridge_obj, client_obj])
    for label, spelling, message in (
            ("hidden", "Private<int>", "undeclared name"),
            ("friend", "Visitor<int>", "undeclared name"),
            ("arity", "Result<int, int>", "too many template arguments")):
        source = write(label + ".cpp", f"import bridge; api::{spelling} item;\n")
        facts = work / (label + ".module.json")
        check.reject_semantic(source, message, flags=[*flags, f"--module-import-facts={facts}"])
        require(not facts.exists(), f"rejected importer published {facts}")


if __name__ == "__main__":
    main()
