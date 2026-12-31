// SPDX-License-Identifier: Apache-2.0
struct Device { volatile int value; };
int main() { Device d(42); return d.value; }
