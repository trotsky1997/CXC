// SPDX-License-Identifier: Apache-2.0
// Narrow strict initialization candidate: scalar, no indirect accesses.
namespace api::inline v2 {
int answer() {
    int record=41;
    record=42;
    return record;
}
}
namespace stable=api::v2;
int main() { return stable::answer(); }
