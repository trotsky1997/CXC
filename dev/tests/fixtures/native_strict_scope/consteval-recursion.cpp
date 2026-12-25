// SPDX-License-Identifier: Apache-2.0
consteval int recurse() { return recurse(); }
int main() { return recurse(); }
