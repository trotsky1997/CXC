// SPDX-License-Identifier: Apache-2.0
int increment(int x) { return ++x; }
int decrement(int x) { return --x; }
int negate(int x) { return -x; }
int divide(int x,int y) { return x/y; }
int remainder(int x,int y) { return x%y; }
int leftshift(int x,int y) { return x<<y; }
int rightshift(int x,int y) { return x>>y; }
int multiply(int x,int y) { return x*y; }
int overflow() { return 2147483647+1; }
