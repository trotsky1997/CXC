// SPDX-License-Identifier: Apache-2.0
extern "C" void bounded_range(volatile unsigned* out) {
    unsigned i = 0;
    do {
        out[i] = i + 3u;
        ++i;
    } while (i < 73u);
}
extern "C" void wrapping_range(volatile unsigned* out) {
    unsigned i = 0;
    do {
        out[i] = i + 4294967295u;
        ++i;
    } while (i < 73u);
}
