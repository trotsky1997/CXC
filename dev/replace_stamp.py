#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Publish a generated maintenance stamp only when its bytes change."""
import os
import sys
from pathlib import Path

def publish(temp: Path, destination: Path) -> None:
    if temp == destination:
        raise ValueError("stamp input and destination must differ")
    content = temp.read_bytes()
    try:
        previous = destination.read_bytes()
    except FileNotFoundError:
        previous = None
    if previous == content:
        temp.unlink()
    else:
        os.replace(temp, destination)

if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: replace_stamp.py TEMP DESTINATION")
    publish(Path(sys.argv[1]), Path(sys.argv[2]))
