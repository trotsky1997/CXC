#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Use the CX workspace's standalone libraries for seed and cross builds."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
import tomllib

SDK = Path(__file__).resolve().parent
ROOT = SDK.parent
NAMES = ("cxlibc", "cxlibcpp", "cxcabi", "cxcrt", "cxcunwind")
OVERLAYS = tuple(sorted(p.name for p in (SDK / "libstdcxx/cxlib").iterdir() if p.is_file()))


def sources(root=ROOT):
    members = tomllib.loads((root / "cx.toml").read_text(encoding="utf-8"))["workspace"]["members"]
    units = {}
    seen = set()
    for name in NAMES:
        if members.get(name) != "sdk/packages/" + name:
            raise ValueError("missing CX runtime package " + name)
        folder = root / members[name]
        pkg = tomllib.loads((folder / "cx.toml").read_text(encoding="utf-8"))
        native = pkg["native"]
        if (pkg["package"]["name"] != name or pkg["package"]["cpp"] != 29 or native["kind"] != "static"
                or native["output"] != "lib" + name + ".a" or not native["sources"]):
            raise ValueError("invalid CX runtime package " + name)
        for path in native["sources"]:
            file = root / path
            if (path != "sdk/runtime/" + file.name or not file.is_file() or file.is_symlink()
                    or file.suffix != ".cpp" or file.stem in seen):
                raise ValueError("unexpected or duplicate source " + path)
            seen.add(file.stem)
        units[name] = list(native["sources"])
    if seen != {p.stem for p in (root / "sdk/runtime").glob("*.cpp")}:
        raise ValueError("CX runtime has unassigned translation units")
    return units


def build(prefix, compiler, triple, archiver, env=None):
    """First seed only. Native generations use cx build --workspace."""
    out = prefix / "lib/gcc" / triple / "17.0.0"
    out.mkdir(parents=True, exist_ok=True)
    public = prefix / "include/c++/17.0.0/cx"
    public.mkdir(parents=True, exist_ok=True)
    for header in sorted((SDK / "runtime/include/cx").iterdir()):
        if header.is_symlink() or not header.is_file() or header.suffix not in (".hpp", ".cppm"):
            raise ValueError("invalid CX runtime header " + str(header))
        temp = public / (header.name + ".new")
        shutil.copyfile(header, temp)
        temp.replace(public / header.name)
    with tempfile.TemporaryDirectory(dir=out, prefix="cxcrt.") as scratch:
        for name, members in sources().items():
            pkg = tomllib.loads((SDK / "packages" / name / "cx.toml").read_text(encoding="utf-8"))
            flags = pkg["native"]["common"]["flags"] + pkg["native"]["release"]["flags"]
            objects = []
            for source in members:
                obj = Path(scratch) / (Path(source).stem + ".o")
                subprocess.run([compiler, "-std=c++29", *flags, "-c", ROOT / source, "-o", obj],
                               env=env, check=True)
                objects.append(obj)
            archive = Path(scratch) / pkg["native"]["output"]
            subprocess.run([archiver, "rcsD", archive, *objects], env=env, check=True)
            archive.replace(out / archive.name)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("prefix", type=Path)
    ap.add_argument("compiler")
    ap.add_argument("triple", choices=["x86_64-pc-linux-gnu", "x86_64-w64-mingw32"])
    ap.add_argument("archiver")
    build(**vars(ap.parse_args()))
