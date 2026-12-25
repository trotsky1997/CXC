// SPDX-License-Identifier: Apache-2.0
// Compile-only negative: Strict disallows mutating the live shared borrow's owner.
int invalid_alias_shared_write() {
    int value=0;
    if (using Value=int; true) {
        const Value& borrowed=value;
        value = 2;
        return borrowed;
    }
    return 0;
}
