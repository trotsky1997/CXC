// SPDX-License-Identifier: Apache-2.0
consteval int identity(int value) { return value; }
int main() {
    int value=7;
    return identity(value);
}
