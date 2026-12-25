// SPDX-License-Identifier: Apache-2.0
// Compile-only negative; never execute a dangling reference.
namespace api::inline v2 {
const int& invalid_owner_escape() {
    const int local=42;
    return local; // expected strict lifetime diagnostic
}
}
