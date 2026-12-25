// SPDX-License-Identifier: Apache-2.0
constexpr int invalid() {
    int local;
    return local;
}
int main() {
    constexpr int value=invalid();
    return value;
}
