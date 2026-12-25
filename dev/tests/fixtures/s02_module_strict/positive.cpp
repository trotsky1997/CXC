// SPDX-License-Identifier: Apache-2.0
// Standard nested inline namespace and namespace alias; no BMI is needed.
namespace api::inline v2 {
struct Owner { int value; };
int answer() {
    const Owner record{42};
    return record.value;
}
}
namespace stable=api::v2;
int main() { return stable::answer()==42 ? 0 : 1; }
