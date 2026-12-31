# SPDX-License-Identifier: Apache-2.0
"""Shared action checks for the S40 ordinary Native driver and inner owners."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess


ROOT = Path(__file__).resolve().parents[2]


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def reject_source(check, label, source, stage, message):
    path = check.work / f"{label}.cpp"
    path.write_text(source + "\n")
    obj = path.with_suffix(".obj")
    report = path.with_suffix(".diagnostics.json")
    check.run(label, [*check.base, f"--diagnostic-facts={report}", "-c", path, "-o", obj], expected=1)
    facts = json.loads(report.read_text())
    require(facts["complete"] and not facts["accepted"] and not obj.exists() and
            facts["source"] == str(path) and facts["diagnosticCount"] > 0, facts)
    first = facts["diagnostics"][0]
    require(first["stage"] == stage and message in first["message"], first)


def selected_order_headers():
    runtime = ROOT / "sdk/runtime/include/cx"
    return {"algorithm": ROOT / "sdk/native-minimal/freestanding-headers/include/algorithm",
            "cx/algorithm_primitives.hpp": runtime / "algorithm_primitives.hpp",
            "cx/native_char_string.hpp": runtime / "native_char_string.hpp",
            "cx/native_vector.hpp": runtime / "native_vector.hpp",
            "cx/native_map.hpp": runtime / "native_map.hpp",
            "cx/native_functional.hpp": runtime / "native_functional.hpp"}


ORDER_COMPONENTS = {
    "algorithm": "headers",
    "cx/algorithm_primitives.hpp": "headers",
    "cx/native_char_string.hpp": "string",
    "cx/native_vector.hpp": "vector",
    "cx/native_map.hpp": "memory",
    "cx/native_functional.hpp": "functional",
}


class NativeCheck:
    """Compile independent real sources in one fresh workspace with one selected SDK."""

    def __init__(self, compiler, directory, runner=None, headers=None, *, edition=23):
        self.edition = edition
        self.compiler = Path(compiler).resolve(strict=True)
        self.sysroot = self.compiler.parent.parent / "sysroot"
        self.work = Path(directory).resolve()
        self.work.mkdir(parents=True, exist_ok=False)
        self.headers = self.work / "headers"
        self.overrides = set(headers or ())
        self.base = [str(self.compiler), "--backend=native", "--target=linux", "--compile-device=cpu",
                     f"-std=c++{self.edition}", f"--sysroot={self.sysroot}", "--sdk-component=freestanding-runtime",
                     "-ffreestanding", "-O0", "-fno-strict-aliasing", f"-I{ROOT / 'dev/src'}"]
        if headers:
            for path, source in headers.items():
                destination = self.headers / path
                require(destination.resolve().is_relative_to(self.headers), f"invalid header path {path}")
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, destination)
            self.base.append(f"-I{self.headers}")
        self.runner = [str(Path(runner).resolve(strict=True))] if runner else []
        self.env = dict(os.environ, LC_ALL="C", NO_COLOR="1")
        for name in ("CX_CXX", "CX_SCANNER", "GCC_EXEC_PREFIX", "COMPILER_PATH", "CPATH",
                     "C_INCLUDE_PATH", "CPLUS_INCLUDE_PATH", "LIBRARY_PATH", "LD_LIBRARY_PATH"):
            self.env.pop(name, None)
        if not runner:
            self.env["PATH"] = str(self.compiler.parent)

    def decimal_header(self, name="decimal_digits_core.hpp"):
        installed = self.sysroot / "usr/lib/cxc/freestanding-string/include/cx" / name
        require(installed.read_bytes() == (ROOT / "sdk/runtime/include/cx" / name).read_bytes(),
                f"installed SDK header differs from checkout: {name}")
        return installed.resolve(strict=True)

    def order_header(self, name):
        if name in self.overrides:
            return self.headers / name
        component = "freestanding-" + ORDER_COMPONENTS[name]
        installed = self.sysroot / "usr/lib/cxc" / component / "include" / name
        require(installed.read_bytes() == selected_order_headers()[name].read_bytes(),
                f"installed SDK header differs from checkout: {name}")
        return installed.resolve(strict=True)

    def run(self, label, argv, expected=0):
        command = self.runner + list(map(str, argv))
        q = subprocess.run(command, cwd=self.work, env=self.env, capture_output=True, timeout=150)
        (self.work / (label + ".json")).write_text(json.dumps({
            "argv": command, "rc": q.returncode, "stdout": q.stdout.decode(errors="replace"),
            "stderr": q.stderr.decode(errors="replace")}, indent=2) + "\n")
        require(q.returncode == expected, f"{label} returned {q.returncode}: {q.stderr.decode(errors='replace')}")
        return q

    def compile_source(self, source, name=None, required=(), symbols=(), *, flags=(), external_inputs=(),
                       course_object=False):
        source = Path(source).resolve(strict=True)
        # CX owners can name their exact project headers. Never broaden the
        # input root to the sibling checkout or arbitrary compiler search paths.
        external = {Path(x).resolve(strict=True) for x in external_inputs}
        name = name or source.stem
        # The Linux driver chooses the private exception ABI for .obj.
        obj = self.work / (name + (".obj" if course_object else ".o"))
        deps = self.work / (name + ".deps.json")
        diag = self.work / (name + ".diag.json")
        require(not obj.exists(), f"object already exists for {name}")
        self.run(name, [*self.base, *flags, f"--dependency-facts={deps}", f"--diagnostic-facts={diag}",
                        "-c", source, "-o", obj])
        d, g = json.loads(deps.read_text()), json.loads(diag.read_text())
        require(d["accepted"] and d["complete"] and d["safety"] == "ordinary-native" and
                d["cxxEdition"] == self.edition and d["source"] == str(source) and d["object"] == str(obj) and d["target"] == "linux-x64" and
                g["accepted"] and g["complete"] and not g["diagnosticCount"], f"invalid facts for {source}")
        with obj.open("rb") as stream:
            header = stream.read(20)
        require(header[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<HH", header, 16) == (1, 62)
                and d["objectBytes"] == obj.stat().st_size, f"invalid x86-64 ELF object for {source}")
        paths = set()
        for row in d["inputs"]:
            path = Path(row["path"]).resolve(strict=True)
            stat = path.stat()
            require((stat.st_dev, stat.st_ino, stat.st_size) == (row["device"], row["inode"], row["bytes"]),
                    f"input changed: {path}")
            if external:
                require(hashlib.sha256(path.read_bytes()).hexdigest() == row["sha256"], f"invalid digest: {path}")
            require(path == source or path in external or path.is_relative_to(ROOT / "dev") or path.is_relative_to(self.sysroot)
                    or (path in required and path.is_relative_to(ROOT / "sdk/runtime"))
                    or path.is_relative_to(self.headers), f"unexpected input for {name}: {path}")
            paths.add(path)
        expected = {source, *required, *external}
        require(expected <= paths, f"missing inputs for {name}: {expected - paths}")
        if symbols:
            table = subprocess.check_output(["readelf", "-Ws", obj], text=True)
            for symbol in symbols:
                require(re.search(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+" + re.escape(symbol) + r"$", table, re.M),
                        f"missing strong definition in {name}: {symbol}")
        print(name, obj.stat().st_size, "bytes", flush=True)
        return obj

    def link_and_run(self, name, objects, expected=42, *, args=(), stdout=b""):
        image = self.work / (name + ".app")
        facts = self.work / (name + ".proof.json")
        self.run(name + "-link", [*self.base, "--linker=cxclinker", "--link-facts", facts, *objects, "-o", image])
        proof = json.loads(facts.read_text())["proof"]
        require(proof["accepted"] and proof["validatedInputs"] and proof["validatedImage"] and
                proof["linker"] == "cxclinker" and proof["target"] == "linux-x86_64" and
                proof["sdkSysroot"] == str(self.sysroot) and proof["executableBytes"] == image.stat().st_size,
                f"invalid link for {name}")
        result = self.run(name + "-run", [image, *args], expected=expected)
        require(result.stdout == stdout, f"unexpected target output from {name}")
        print(name, "target", result.returncode, flush=True)

    def reject_semantic(self, source, message, *, location=None, flags=()):
        source = Path(source).resolve(strict=True)
        name = source.stem
        diag = self.work / (name + ".diag.json")
        obj = self.work / (name + ".o")
        require(not obj.exists() and not diag.exists(), f"existing output for {name}")
        self.run(name, [*self.base, *flags, f"--diagnostic-facts={diag}", "-c", source, "-o", obj], expected=1)
        facts = json.loads(diag.read_text())
        require(facts["complete"] and not facts["accepted"] and not obj.exists() and
                facts["source"] == str(source), f"unexpected rejection for {name}")
        first = facts["diagnostics"][0]
        require(first["stage"] == "semantic" and first["message"] == message and
                Path(first["location"]["file"]).resolve(strict=True) == (location or source), first)
        print(name, "semantic refusal", message, flush=True)
