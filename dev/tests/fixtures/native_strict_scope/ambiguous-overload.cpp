// SPDX-License-Identifier: Apache-2.0
int pick(int x) { return x; }
int pick(unsigned int x) { return 1; }
int main() { return pick(7L); }
