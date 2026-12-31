#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
from native_s40_selected_cases import run_cases


if __name__ == "__main__":
    run_cases("constraint_adl", {"hook": (), "late": (), "scope": (), "classagg": ("string",)},
              component="string", refusals=(("missing", "undeclared name"),))
