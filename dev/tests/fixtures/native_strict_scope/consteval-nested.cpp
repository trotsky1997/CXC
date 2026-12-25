// SPDX-License-Identifier: Apache-2.0
constexpr int identity(int value) { return value; }
consteval int answer() { return identity(41)+1; }
int main() {
    constexpr int value=answer();
    return identity(value)==42 ? 0 : 1;
}
