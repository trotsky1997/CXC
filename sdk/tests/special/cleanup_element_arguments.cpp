// SPDX-License-Identifier: Apache-2.0
#include "cleanup_element_support.hpp"
int main()
{
    // A noexcept constructor completes before its default argument's
    // destructor throws: that element is part of the constructed prefix.
    using namespace cleanup_unit;
    if (!argument_exception<4>(1) || !argument_exception<4>(3) || !argument_exception<12>(10)) return 1;
    // Re-enter the same lowered functions with different failure points.
    if (!argument_exception<4>(2) || !argument_exception<12>(1)) return 1;
    return 0;
}
