// SPDX-License-Identifier: Apache-2.0
// Linked with the ordinary CXC object's extern C function on Linux x86-64.
extern "C" int twice_plus(int value);

int main() {
    return twice_plus(0) == 9 && twice_plus(14) == 37 &&
           twice_plus(-12) == -15 ? 0 : 1;
}
