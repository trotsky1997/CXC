#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Extract, verify and patch the CXC hosted sources in an isolated work tree."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SNAPSHOT = "17-20261213"
TAR = "gcc-" + SNAPSHOT + ".tar.xz"
SHA = "ac3fcd81d22070cd870548d6b9cac088bd7b535378b0433c5c9abf18b4eb9bce"
URL = f"https://gcc.gnu.org/pub/gcc/snapshots/{SNAPSHOT}/{TAR}"
PATCHES = sorted((HERE / "patches").glob("*.patch"))
EXTENSIONS = sorted((HERE / "gcc").glob("*.inc"))
EPOCH = 1797120000  # Date of the snapshot, UTC. Stable GCC module version.


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def fetch(dest):
    if dest.exists():
        if digest(dest) != SHA:
            raise ValueError(f"unexpected source digest: {dest}")
        return
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as f:
        tmp = Path(f.name)
    try:
        subprocess.run(["curl", "-fLSs", "--proto", "=https", "--retry", "3",
                        "--output", str(tmp), URL], check=True)
        if digest(tmp) != SHA:
            raise ValueError(f"incorrect SHA-256, source from {URL}")
        tmp.replace(dest)
    finally:
        tmp.unlink(missing_ok=True)


def generation():
    return {"schema": "cxc.source.v1", "snapshot": SNAPSHOT, "sha256": SHA,
            "url": URL, "patches": {p.relative_to(HERE).as_posix(): digest(p)
                                     for p in PATCHES + EXTENSIONS}}


def apply(archive, dest):
    if not PATCHES or not EXTENSIONS:
        raise ValueError("CXC sources are incomplete")
    fetch(archive)
    marker = dest / ".cxc-source.json"
    stamp = generation()
    if marker.is_file() and json.loads(marker.read_text()) == stamp:
        return
    if dest.exists():
        raise ValueError(f"refusing to replace {dest}, use a new --work for different inputs")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent, prefix="prepare-") as td:
        root = Path(td) / "source"
        root.mkdir()
        subprocess.run(["tar", "-xf", str(archive), "--strip-components=1",
                        "--no-same-owner", "-C", str(root)], check=True)
        for patch in PATCHES:
            print(f"applying {patch.name}", flush=True)
            with patch.open("rb") as f:
                subprocess.run(["patch", "-p1", "--fuzz=0", "--batch", "--quiet"],
                               cwd=root, stdin=f, check=True)
        for inc in EXTENSIONS:
            shutil.copyfile(inc, root / "gcc/cp" / inc.name)
        os.utime(root / "gcc/cp/module.cc", (EPOCH, EPOCH))
        (root / marker.name).write_text(json.dumps(stamp, sort_keys=True, indent=2) + "\n")
        root.rename(dest)


def install_headers(src, prefix):
    """Overlay all patched public files, including generated module sources."""
    include = prefix / "include/c++/17.0.0"
    if not (include / "bits/version.h").is_file():
        raise ValueError(f"not a GCC 17 prefix: {prefix}")
    root = src / "libstdc++-v3"
    touched = set()
    for p in PATCHES:
        for line in p.read_text().splitlines():
            if line.startswith("+++ b/libstdc++-v3/include/"):
                touched.add(Path(line.split("/include/", 1)[1]))
    for p in sorted(touched):
        if p.suffix == ".def":
            continue
        dst = include / (p.name if p.parts[0] in {"std", "c_global", "c_compatibility"} else p)
        dst.parent.mkdir(parents=True, exist_ok=True)
        if dst.is_symlink():
            dst.unlink()
        shutil.copyfile(root / "include" / p, dst)
    modsrc = root / "src/c++23"
    (include / "bits/std.cc").write_bytes((modsrc / "std.cc.in").read_bytes()
                                          + (modsrc / "std-clib.cc.in").read_bytes())
    subprocess.run(["python3", "-I", str(HERE / "install_support.py"), str(prefix)], check=True)
    license_dir = prefix / "share/cxc/licenses"
    for name in ("COPYING", "COPYING3", "COPYING.RUNTIME", "COPYING.LIB", "COPYING3.LIB"):
        shutil.copyfile(src / name, license_dir / name)
    shutil.copyfile(HERE.parent / "LICENSE", license_dir / "cppgm.LICENSE")
    shutil.copyfile(src / ".cxc-source.json", license_dir.parent / "gcc-source.json")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--src", type=Path, required=True)
    ap.add_argument("--archive", type=Path, help="Use the pinned tar.xz, downloading if missing")
    ap.add_argument("--install", type=Path, help="Stage CXC headers in an installed prefix")
    opts = ap.parse_args()
    if opts.archive:
        apply(opts.archive.resolve(), opts.src.resolve())
    if opts.install:
        install_headers(opts.src.resolve(), opts.install.resolve())
    if not (opts.archive or opts.install):
        ap.error("--archive or --install required")
