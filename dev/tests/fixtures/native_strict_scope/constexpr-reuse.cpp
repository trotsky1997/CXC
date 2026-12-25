// SPDX-License-Identifier: Apache-2.0
constexpr int identity(int value) { return value; }
int main() {
    constexpr int first=identity(7);
    constexpr int second=identity(7);
    return first==7 && second==7 ? 0 : 1;
}
