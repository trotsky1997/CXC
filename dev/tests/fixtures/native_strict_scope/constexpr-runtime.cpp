// SPDX-License-Identifier: Apache-2.0
constexpr int identity(int value) { return value; }
int main() {
    int value=42;
    return identity(value)==42 ? 0 : 1;
}
