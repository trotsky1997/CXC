#!/usr/bin/env python3
"""Run one documentation acceptance stage; skipped stages are never reported as passing."""

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def existing(value, *, directory=False):
    path = Path(value).expanduser().resolve()
    if directory:
        if not path.is_dir():
            raise ValueError(f"not a directory: {path}")
    elif not path.is_file():
        raise ValueError(f"not a file: {path}")
    return str(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", required=True, choices=("site", "manual", "browser"))
    parser.add_argument("--binary", help="exact path of the previously built native driver")
    parser.add_argument("--chromium", help="path of the Chromium executable for explicit browser stage")
    parser.add_argument("--playwright", help="path to installed Playwright module for explicit browser stage")
    args = parser.parse_args()
    env = os.environ.copy()
    try:
        if args.stage == "manual":
            if not args.binary:
                parser.error("manual stage requires --binary")
            binary = existing(args.binary)
            command = [sys.executable, str(ROOT / "dev/tests/manual_quickstart_cli.py"),
                       "--compiler", binary]
            cwd = ROOT
        else:
            cwd = ROOT / "site"
            if args.stage == "browser":
                if not args.chromium or not args.playwright:
                    parser.error("browser stage requires --chromium and --playwright")
                env["CHROMIUM_PATH"] = existing(args.chromium)
                playwright = Path(args.playwright).expanduser().resolve()
                if not playwright.exists():
                    parser.error("Playwright installation path does not exist")
                env["PLAYWRIGHT_MODULE"] = str(playwright)
                command = ["npm", "run", "test:browser"]
            else:
                command = ["npm", "test"]
    except ValueError as error:
        parser.error(str(error))
    print("RUN documentation stage:", args.stage, flush=True)
    result = subprocess.run(command, cwd=cwd, env=env)
    if result.returncode:
        print("FAIL documentation stage:", args.stage, flush=True)
        return result.returncode
    print("PASS documentation stage:", args.stage, flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
