// SPDX-License-Identifier: Apache-2.0
consteval int increment(int value) { return value+1; }
int main() { return increment(41)==42 ? 0 : 1; }
