#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Package the CXC SDK that was reproduced in a joint CX+CXC bootstrap."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def windows(prefix, output):
    with zipfile.ZipFile(output, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for path in sorted(prefix.rglob("*")):
            if path.is_symlink():
                raise ValueError("unexpected link " + str(path))
            if path.is_file():
                item = zipfile.ZipInfo("cxc/" + path.relative_to(prefix).as_posix(), (2026, 12, 20, 0, 0, 0))
                item.create_system, item.external_attr = 0, 32
                item.compress_type = zipfile.ZIP_DEFLATED
                with path.open("rb") as src, z.open(item, "w") as dst:
                    shutil.copyfileobj(src, dst)
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() is not None:
            raise ValueError("damaged compiler archive")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--host", required=True, type=Path)
    cli.add_argument("--cx-source", required=True, type=Path)
    cli.add_argument("--out", required=True, type=Path)
    cli.add_argument("--windows-drive", action="append", metavar="DRIVE=ROOT",
                     help="map an original Windows evidence drive to a canonical local directory (repeatable)")
    args = cli.parse_args()
    host = args.host.resolve(strict=True)
    source = args.cx_source.resolve(strict=True)
    sdk = host / "lib/cxc"
    platform = json.loads((sdk / "share/cxc/sdk.json").read_bytes())["host"]
    verification = runpy.run_path(str(source / "tools/verify_host.py"))
    try:
        windows_drives = verification["parse_windows_drives"](args.windows_drive)
    except ValueError as error:
        cli.error(str(error))
    proof = verification["verify"](host, platform, compiler_source=ROOT,
                                   windows_drives=windows_drives)
    runpy.run_path(str(source / "tools/cxc_sdk.py"))["inventory"](sdk, platform)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    name = f"cxc-{platform}-x64" + (".zip" if platform == "windows" else ".tar.zst")
    if (out / name).exists():
        raise ValueError("choose a new release directory")
    with tempfile.TemporaryDirectory(dir=out, prefix="stage-") as temp:
        prefix = Path(temp) / "cxc"
        shutil.copytree(sdk, prefix, symlinks=True)
        share = prefix / "share/cxc"
        for path in [ROOT / "NOTICE", ROOT / "LICENSE", ROOT / "sdk/SOURCES.md",
                     ROOT / "sdk/BOOTSTRAP.md", host / "self-host.json"]:
            shutil.copyfile(path, share / path.name)
        output = Path(temp) / name
        if platform == "windows":
            windows(prefix, output)
        else:
            runpy.run_path(str(source / "tools/release.py"))["pack"](prefix, output)
            subprocess.run(["tar", "-tf", output], stdout=subprocess.DEVNULL, check=True)
        info = dict(platform=platform, name=name, selfHost=proof, sha256=sha(output),
                    bytes=output.stat().st_size)
        output.rename(out / name)
        (out / (name + ".json")).write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
        print(json.dumps(info))


if __name__ == "__main__":
    main()
