// SPDX-License-Identifier: Apache-2.0
struct Inner { int x; };
struct Flat { Inner a; int b; };
int main() { Flat value(40,2); return value.a.x+value.b; }
