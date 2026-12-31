// SPDX-License-Identifier: Apache-2.0
#include "preprocess/expr/pp_arithmetic.h"

bool sign(PPValue x) { return x.is_unsigned; }
PPValue force(PPValue x) {
    x.is_unsigned = true;
    return x;
}
