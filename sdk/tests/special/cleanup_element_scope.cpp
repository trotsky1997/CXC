// SPDX-License-Identifier: Apache-2.0
#include "cleanup_element_support.hpp"
int main()
{
    using namespace cleanup_unit;
    // Normal scope exit, exception propagation and a jump out of the try
    // all destroy the complete array in reverse order, then its outer guard.
    if (!scope_exit<4>(0) || !scope_exit<4>(1) || !scope_exit<4>(2)) return 1;
    if (!scope_exit<12>(0) || !scope_exit<12>(1) || !scope_exit<12>(2)) return 1;
    return 0;
}
