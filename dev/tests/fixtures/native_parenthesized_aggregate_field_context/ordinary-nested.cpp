// SPDX-License-Identifier: Apache-2.0
struct Inner { int x; };
struct Outer { Inner a; int b; };
int main(){Outer value(Inner{1},2);return 42;}
