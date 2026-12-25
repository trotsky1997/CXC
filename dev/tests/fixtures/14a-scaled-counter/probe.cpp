// SPDX-License-Identifier: Apache-2.0
extern "C" void literal_scale(volatile long long* out, long long n) {
    for (long long i=0; i<n; ++i)
        out[i]=i*13;
}
extern "C" void invariant_scale(volatile long long* out, long long n, long long factor) {
    for (long long i=0; i<n; ++i)
        out[i]=(i+3)*factor;
}
// Factor changes inside loop; it cannot use the same fixed-factor recurrence.
extern "C" void varying_scale(volatile long long* out, long long n) {
    for (long long i=0; i<n; ++i)
        out[i]=i*(i+3);
}
