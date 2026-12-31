#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Check real external declarations, GNU x64 ABI layout and production CX consumers."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess

from native_s40_check import NativeCheck, ROOT, require

FIXTURES = ROOT / "dev/tests/fixtures/native_external_c_headers"
SQL, ARCHIVE, YAML, EVP, SSL = "sqlite3.h", "archive.h", "yaml.h", "openssl/evp.h", "openssl/ssl.h"
ENTRY = "archive_entry.h"
PROBES = (SQL, ARCHIVE, YAML, EVP, SSL)
CONSUMERS = {
    "cache": (SQL,), "catalog_collect_conan": (YAML,),
    "catalog_gzip_writer": (ARCHIVE, ENTRY), "catalog_http_sqlite_data": (SQL,),
    "catalog_index_query": (SQL,), "catalog_local_index": (SQL,), "catalog_reverse_dependencies": (SQL,),
    "catalog_winget_yaml_document": (YAML,), "conan_recipe": (YAML,), "conda": (ARCHIVE, SQL),
    "digest": (EVP,), "doc_standard": (ARCHIVE, ENTRY), "homebrew": (SQL,), "lint": (YAML,),
    "native_catalog_gzip": (ARCHIVE, ENTRY), "source_archive": (ARCHIVE, ENTRY),
    "winget": (ARCHIVE, ENTRY, SQL),
    "support/cx/http/tls_server_openssl": (SSL, EVP, "openssl/err.h"),
    # Source branches using the external interfaces only in other profiles.
    "content_hash": (), "distribution": (),
}
IMPORTS = {
    "cache": ("sqlite3_finalize", "sqlite3_prepare_v2"), "digest": ("EVP_MD_CTX_new", "EVP_MD_CTX_free"),
    "source_archive": ("archive_read_new", "archive_read_free"),
    "catalog_winget_yaml_document": ("yaml_parser_initialize", "yaml_parser_set_input_string"),
    "tls_server_openssl": ("SSL_CTX_new",),
}


def build(check, source, flags, roots, external, required):
    name = source.stem
    obj, deps, diag = (check.work / (name + ext) for ext in (".o", ".deps.json", ".diag.json"))
    require(not obj.exists(), f"stale object {obj}")
    command = [*check.base, *flags, f"--dependency-facts={deps}", f"--diagnostic-facts={diag}",
               "-c", source, "-o", obj]
    check.run(name, command)
    d, g = json.loads(deps.read_text()), json.loads(diag.read_text())
    require(d["accepted"] and d["complete"] and d["safety"] == "ordinary-native" and
            d["cxxEdition"] == check.edition and d["target"] == "linux-x64" and
            d["source"] == str(source) and d["object"] == str(obj) and
            g["accepted"] and g["complete"] and not g["diagnosticCount"], f"invalid facts {name}")
    header = obj.read_bytes()[:20]
    require(header[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", header, 16) == (1, 62)
            and obj.stat().st_size == d["objectBytes"], f"incorrect object {name}")
    observed = set()
    for row in d["inputs"]:
        path = Path(row["path"]).resolve(strict=True)
        info = path.stat()
        require(path == source or path.is_relative_to(check.sysroot) or path.is_relative_to(external)
                or any(path.is_relative_to(r) for r in roots), f"unselected input {path}")
        require((info.st_dev, info.st_ino, info.st_size) == (row["device"], row["inode"], row["bytes"])
                and hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"], f"changed input {path}")
        if path.is_relative_to(external):
            observed.add(path.relative_to(external).as_posix())
    require(set(required) <= observed and (bool(required) == bool(observed)), f"wrong external headers {name}")
    if name in IMPORTS:
        symbols = subprocess.check_output(["readelf", "-Ws", obj], text=True)
        imports = {line.split()[-1] for line in symbols.splitlines() if " UND " in line}
        require(set(IMPORTS[name]) <= imports, f"missing C imports for {name}")
    print(name, obj.stat().st_size, "bytes", flush=True)
    return obj


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--cx-root", type=Path, required=True)
    parser.add_argument("--external-include", type=Path, required=True)
    parser.add_argument("--directory", type=Path, required=True)
    parser.add_argument("--runner", type=Path)
    parser.add_argument("--host-cxx", default="g++", help="GNU Linux x86-64 maintenance compiler")
    parser.add_argument("--host-runner", type=Path)
    args = parser.parse_args()
    check = NativeCheck(args.compiler, args.directory, args.runner, edition=29)
    check.base += ["-nostdinc", "-nostdinc++"]
    external = args.external_include.resolve(strict=True)
    project = args.cx_root.resolve(strict=True)
    includes = check.sysroot / "usr/lib/cxc/freestanding-platform/include"
    for name in ("stdarg.h", "stdlib.h", "stdio.h", "time.h", "inttypes.h", "pthread.h",
                 "sys/time.h", "sys/types.h", "errno.h"):
        source = ROOT / "sdk/native-minimal/freestanding-platform/include" / name
        require((includes / name).read_bytes() == source.read_bytes(), f"stale {name}")
    require((check.sysroot / "usr/include/string.h").read_bytes() ==
            (ROOT / "sdk/native-minimal/include/string.h").read_bytes(), "stale string.h")
    flags = ["-I", external]
    for header in PROBES:
        source = check.work / ("probe-" + Path(header).name + ".cpp")
        source.write_text(f"#include <{header}>\nint main(){{return 42;}}\n")
        build(check, source, flags, (), external, [header])
    layout = build(check, FIXTURES / "abi.cpp", flags, (), external, (*PROBES, ENTRY))
    check.link_and_run("abi", [layout])
    callbacks = check.compile_source(FIXTURES / "callbacks.cpp")
    check.link_and_run("callbacks", [callbacks])
    check.reject_semantic(FIXTURES / "bad-callback.cpp", "no viable function for the call")
    reference = check.work / "reference"
    reference.mkdir()
    for name in ("abi", "callbacks"):
        image = reference / (name + ".host")
        subprocess.run([args.host_cxx, "-std=c++23", "-O0", *flags, FIXTURES / (name + ".cpp"), "-o", image],
                       check=True, timeout=120)
        runner = [args.host_runner.resolve(strict=True)] if args.host_runner else []
        result = subprocess.run([*runner, image], cwd=reference, capture_output=True, timeout=45)
        require(result.returncode == 42 and not result.stdout and not result.stderr, f"host failed: {result}")
    data = (check.work / "layout.bin").read_bytes()
    require(len(data) == 33 * 8 and data == (reference / "layout.bin").read_bytes(), "GNU ABI mismatch")
    roots = tuple(project / path for path in ("src", "support", "examples/core-next/compat", "third_party/include"))
    cxflags = [token for root in roots for token in ("-I", root)]
    cxflags.extend([*flags, "-DCX_HAS_IPC=1", "-DCX_WITH_TENSOR=1", "-DCX_EMBED_SCHEMA",
                    '-DCX_VERSION="0.1.0-dev"', "-DNOMINMAX", "-DWIN32_LEAN_AND_MEAN"])
    objects = {}
    for role, required in CONSUMERS.items():
        src = project / (role + ".cpp") if role.startswith("support/") else roots[0] / (role + ".cpp")
        obj = build(check, src, cxflags, roots, external, required)
        objects[role] = {"objectBytes": obj.stat().st_size, "headers": required}
    report = {"layoutSha256": hashlib.sha256(data).hexdigest(), "items": 33, "headers": list(PROBES),
              "consumers": sum(bool(headers) for headers in CONSUMERS.values()), "objects": objects,
              "externalLibrariesLinked": False}
    (check.work / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    print("External C declarations, ABI and CX objects passed")


if __name__ == "__main__":
    main()
