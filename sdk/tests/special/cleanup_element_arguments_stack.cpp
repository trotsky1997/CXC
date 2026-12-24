// SPDX-License-Identifier: Apache-2.0
#include "cleanup_element_support.hpp"
int main()
{
    using namespace cleanup_unit;
    reset();
    throw_argument_at = 2;
    bool caught = false;
    try
    {
        Scope scope;
        PairedElement elements[4];
        append(999);
    }
    catch (int code) { caught = code == 302; }
    if (!caught || alive || overflow || argument_count != 2 || target_attempts != 1) return 1;
    int cursor = 0;
    // Both arguments finish before the completed element is destroyed.
    if (!next(cursor, 1) || !next(cursor, 102) || !next(cursor, 101) ||
        !next(cursor, -1) || !next(cursor, 900) || cursor != event_count) return 1;
    return 0;
}
