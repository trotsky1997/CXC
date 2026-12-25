// SPDX-License-Identifier: Apache-2.0
constexpr int identity(int value) { return value; }
int main() {
    constexpr int value=identity(42);
    return value==42 ? 0 : 1;
}
