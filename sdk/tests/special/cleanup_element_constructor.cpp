// SPDX-License-Identifier: Apache-2.0
#include "cleanup_element_support.hpp"
int main()
{
    using namespace cleanup_unit;
    // A throwing constructor never commits its element to the live prefix.
    if (!constructor_exception<4>(1) || !constructor_exception<4>(3) || !constructor_exception<12>(10)) return 1;
    if (!constructor_exception<4>(2) || !constructor_exception<12>(1)) return 1;
    return 0;
}
