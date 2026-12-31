#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
from native_s40_selected_cases import run_cases


if __name__ == "__main__":
    run_cases("selected_iomanip", {
        "streams": ("sstream", "locale", "iomanip", "cx/istream.hpp", "cx/iomanip.hpp", "cx/native_ios.hpp")
    }, component="string")
