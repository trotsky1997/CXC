// SPDX-License-Identifier: Apache-2.0
constexpr int increment(int value) {
    return value+1;
}
int main() {
    constexpr int known=increment(41);
    return known==42 ? 0 : 1;
}
