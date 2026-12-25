#!/usr/bin/env python3
"""Trace the public scan used by CX and compare module edges to a real GNU scan."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument("--compiler", required=True, type=Path)
p.add_argument("--reference", default="g++")
p.add_argument("--native-only", action="store_true")
args = p.parse_args()
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    (root / "select.h").write_text("#define ACTIVE 1\n")
    for name, source, provided, required in (
        ("plain", "int value;\n", {}, set()),
        ("api", "module;\n#include \"select.h\"\nexport module demo;\n#if ACTIVE\nexport import :unit;\n#endif\n", {"demo":True}, {"demo:unit"}),
        ("public_part", "export module demo:unit;\n", {"demo:unit":True}, set()),
        ("private_part", "module demo:detail;\nimport :unit;\n", {"demo:detail":False}, {"demo:unit"}),
        ("impl", "module demo;\nimport helper;\n", {}, {"demo","helper"}),
        ("consumer", "import demo;\nint answer();\n", {}, {"demo"}),
    ):
        src = root / (name + ".cpp")
        src.write_text(source)
        engines=[("native",str(args.compiler.resolve()),["--backend=native"])]
        if not args.native_only: engines.append(("gnu",args.reference,[]))
        for engine, exe, flags in engines:
            prefix = root / (name + "." + engine)
            pp, ddi, dep = [Path(str(prefix) + ext) for ext in (".ii", ".ddi", ".d")]
            target = name + ".o"
            run = subprocess.run([exe, *flags, "-std=c++23", "-fmodules-ts", "-E", "-MD", "-MF", str(dep), "-fdeps-format=p1689r5", "-fdeps-file=" + str(ddi), "-fdeps-target=" + target, str(src), "-o", str(pp)], cwd=root, text=True, capture_output=True)
            assert run.returncode == 0, (name, engine, run.stderr)
            doc = json.loads(ddi.read_text())
            assert len(doc["rules"]) == 1, doc
            if engine == "native":
                assert (doc["version"],doc.get("revision",0)) == (1,0), doc
            else: # GCC 14 reports (0,0); compare dependency facts, not vendor envelope.
                assert doc["version"] in (0,1), doc
            rule = doc["rules"][0]
            assert rule["primary-output"] == target, rule
            assert {e["logical-name"]:e.get("is-interface", True) for e in rule.get("provides", [])} == provided, (engine, name, rule)
            assert {e["logical-name"] for e in rule.get("requires", [])} == required, (engine, name, rule)
            assert pp.exists() and src.name in dep.read_text(), (name, engine)
            if name == "api":
                assert "select.h" in dep.read_text() and "export import" in " ".join(pp.read_text().split())
    src=root/"protected.cpp"
    header=root/"protected.h"
    header.write_text("#define ACTIVE 1\n")
    src.write_text('#include "protected.h"\nexport module protected_unit;\n')
    for aliased in (src, header,root/"result.ii",root/"result.d",root/"result.o"):
        if not aliased.exists(): aliased.write_bytes(b"preserve\n")
        saved=aliased.read_bytes()
        cmd=[str(args.compiler.resolve()),"--backend=native","-std=c++23","-E","-MD","-MF",str(root/"result.d"),"-fdeps-format=p1689r5","-fdeps-file="+str(aliased),"-fdeps-target="+str(root/"result.o"),str(src),"-o",str(root/"result.ii")]
        failure=subprocess.run(cmd,capture_output=True,cwd=root)
        assert failure.returncode and aliased.read_bytes()==saved, (aliased, failure)
print("P1689: six real Native CXCfronted requests + five output alias protections" if args.native_only else "P1689: six real native / GNU request pairs")
