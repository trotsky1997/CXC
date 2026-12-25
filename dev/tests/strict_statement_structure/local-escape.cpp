// SPDX-License-Identifier: Apache-2.0
// Compile-only negative: a selection-local owner cannot escape its scope.
const int& invalid_alias_lifetime() {
    if (using Value=int; true) {
        Value local=7;
        return local;
    }
    static const int stable=0;
    return stable;
}
