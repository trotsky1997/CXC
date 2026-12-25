// SPDX-License-Identifier: Apache-2.0
// Entire translation unit is native frontend input, no imported SDK headers.
namespace api::inline v2 {
struct Owner { int value; };
int answer() {
    const Owner record{42};
    return record.value;
}
}
namespace stable=api::v2;
int main() { return stable::answer(); }
