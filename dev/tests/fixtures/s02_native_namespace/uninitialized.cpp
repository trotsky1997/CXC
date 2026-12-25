// SPDX-License-Identifier: Apache-2.0
// Compile-only: this deliberate invalid read is never executed.
namespace api::inline v2 {
int missing() {
    int value;
    return value; // expected local initialization diagnostic
}
}
