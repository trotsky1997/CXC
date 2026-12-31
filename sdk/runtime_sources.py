#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Build the standalone runtime seed and install its public SDK surfaces."""
import argparse
import importlib.util
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import tomllib

SDK = Path(__file__).resolve().parent
ROOT = SDK.parent
NAMES = ("cxlibc", "cxlibcpp", "cxcabi", "cxcrt", "cxcunwind")
OVERLAYS = tuple(sorted(p.name for p in (SDK / "libstdcxx/cxlib").iterdir() if p.is_file()))
# These files are built by install_native_minimal.py. Mixing its Linux
# implementation with the five cross-SDK archives would change their ABI.
# verify_workspace checks this partition against the installer's own members.
NATIVE_ONLY = frozenset({
    "loopback_foundation", "math_power_extended", "math_reduced_trig", "mkdtemp",
    "native_abort", "native_memory_allocation", "native_output", "native_physical_memory",
    "native_pinned_regular_read_linux", "native_platform_linux", "native_process_linux",
    "native_stdexcept", "native_system_error", "system_foundation",
})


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
        for source in native["sources"]:
            file = root / source
            if (source != "sdk/runtime/" + file.name or not file.is_file() or file.is_symlink()
                    or file.suffix != ".cpp" or file.stem in seen):
                raise ValueError("unexpected or duplicate source " + source)
            seen.add(file.stem)
        units[name] = list(native["sources"])
    if overlap := seen & NATIVE_ONLY:
        raise ValueError("Native-only files assigned to cross-SDK archives: " + ", ".join(sorted(overlap)))
    for stem in NATIVE_ONLY:
        _ordinary_file(root / "sdk/runtime" / (stem + ".cpp"))
    extra = {p.stem for p in (root / "sdk/runtime").glob("*.cpp")} - seen - NATIVE_ONLY
    if extra:
        raise ValueError("CX runtime has unassigned translation units: " + ", ".join(sorted(extra)))
    return units


def _ordinary_file(source):
    source = Path(source).absolute()
    info = source.lstat()
    if not stat.S_ISREG(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
        raise ValueError("expected an ordinary SDK input " + str(source))
    for parent in source.parents:
        entry = parent.lstat()
        if stat.S_ISLNK(entry.st_mode) or getattr(entry, "st_file_attributes", 0) & 0x400:
            raise ValueError("SDK input crosses a link or reparse point " + str(parent))
    return source


def _make_directory(directory):
    directory = Path(directory).absolute()
    for current in [*reversed(directory.parents), directory]:
        if not os.path.lexists(current):
            current.mkdir()
        info = current.lstat()
        if (not stat.S_ISDIR(info.st_mode) or stat.S_ISLNK(info.st_mode)
                or getattr(info, "st_file_attributes", 0) & 0x400):
            raise ValueError("SDK output directory is not ordinary " + str(current))
    return directory


def _copy_atomic(source, destination):
    source, destination = _ordinary_file(source), Path(destination).absolute()
    _make_directory(destination.parent)
    if os.path.lexists(destination):
        _ordinary_file(destination)
    with tempfile.NamedTemporaryFile(dir=destination.parent, prefix="." + destination.name + ".",
                                     suffix=".new", delete=False) as temporary:
        scratch = Path(temporary.name)
    try:
        shutil.copyfile(source, scratch)
        scratch.replace(destination)
    finally:
        scratch.unlink(missing_ok=True)


def install_headers(prefix, root=ROOT):
    """Install the include locations selected by CXC's freestanding driver.

    The cxlib directory must remain ahead of the underlying libstdc++ headers:
    wrappers using include_next are not replacements for those original headers.
    """
    standard = Path(prefix) / "include/c++/17.0.0"
    public = standard / "cx"
    public_count = overlay_count = 0
    for header in sorted((root / "sdk/runtime/include/cx").iterdir()):
        if header.is_symlink() or not header.is_file() or header.suffix not in (".h", ".hpp", ".cppm"):
            raise ValueError("invalid CX runtime header " + str(header))
        _copy_atomic(header, public / header.name)
        public_count += 1
    for overlay in sorted((root / "sdk/libstdcxx/cxlib").iterdir()):
        if overlay.is_symlink() or not overlay.is_file():
            raise ValueError("invalid standard header overlay " + str(overlay))
        # Standard headers such as cstdio and vector intentionally have no suffix.
        _copy_atomic(overlay, standard / "cxlib" / overlay.name)
        overlay_count += 1
    clock_header = standard / "bits/chrono.h"
    clock_status = "underlying-header-not-included"
    if clock_header.is_file():
        hook = root / "sdk/chrono_headers.py"
        if not hook.is_file():
            raise ValueError("bundled chrono header requires its native clock installer")
        spec = importlib.util.spec_from_file_location("cxc_runtime_chrono_headers", hook)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        clock_status = module.install_clock_header(Path(prefix))
    return {"publicHeaders": public_count, "standardOverlays": overlay_count,
            "chronoClockHeader": clock_status}


def install_archives(prefix, triple, artifacts):
    """Install explicitly reported native artifacts; no output-path guessing."""
    if triple not in ("x86_64-pc-linux-gnu", "x86_64-w64-mingw32"):
        raise ValueError("unsupported runtime target " + triple)
    if set(artifacts) != set(NAMES):
        raise ValueError("the artifact report must name each runtime component exactly once")
    output = Path(prefix) / "lib/gcc" / triple / "17.0.0"
    for name in NAMES:
        _copy_atomic(artifacts[name], output / ("lib" + name + ".a"))


def build(prefix, compiler, triple, archiver, env=None):
    """First seed only. Native generations use cx build --workspace."""
    prefix = Path(prefix)
    if triple not in ("x86_64-pc-linux-gnu", "x86_64-w64-mingw32"):
        raise ValueError("unsupported runtime target " + triple)
    out = prefix / "lib/gcc" / triple / "17.0.0"
    out.mkdir(parents=True, exist_ok=True)
    install_headers(prefix)
    with tempfile.TemporaryDirectory(dir=out, prefix="cxcrt.") as scratch:
        for name, members in sources().items():
            pkg = tomllib.loads((SDK / "packages" / name / "cx.toml").read_text(encoding="utf-8"))
            flags = pkg["native"]["common"]["flags"] + pkg["native"]["release"]["flags"]
            objects = []
            for source in members:
                obj = Path(scratch) / (Path(source).stem + ".o")
                subprocess.run([compiler, "-std=c++29", *flags,
                                "-I", str(SDK / "runtime/include"),
                                "-c", str(ROOT / source), "-o", str(obj)], env=env, check=True)
                objects.append(obj)
            archive = Path(scratch) / pkg["native"]["output"]
            subprocess.run([archiver, "rcsD", str(archive), *(str(obj) for obj in objects)],
                           env=env, check=True)
            archive.replace(out / archive.name)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("prefix", type=Path)
    ap.add_argument("compiler")
    ap.add_argument("triple", choices=["x86_64-pc-linux-gnu", "x86_64-w64-mingw32"])
    ap.add_argument("archiver")
    build(**vars(ap.parse_args()))
