// SPDX-License-Identifier: Apache-2.0
#include <climits>
#include <cstdio>
extern "C" unsigned affine_same32(unsigned);
extern "C" unsigned long long affine_same64(unsigned long long);
extern "C" unsigned affine_other_root(unsigned, unsigned);
extern "C" unsigned affine_other_scale(unsigned);
int main()
{
    static_assert(UINT_MAX == 4294967295u);
    static_assert(ULLONG_MAX == 18446744073709551615ull);
    const unsigned inputs32[] = {0u, 1u, 17u, 2147483648u, 4294967295u};
    const unsigned long long inputs64[] = {0ull, 1ull, 17ull, 9223372036854775808ull, 18446744073709551615ull};
    for (unsigned v : inputs32)
        if (affine_same32(v) != 46u) {
            std::fprintf(stderr, "same root32 mismatch\n"); return 1;
        }
    for (auto v : inputs64)
        if (affine_same64(v) != 18446744073709551528ull) {
            std::fprintf(stderr, "same root64 mismatch\n"); return 1;
        }
    struct RootCase { unsigned x, y, want; };
    const RootCase roots[] = {
        {0u,1u,33u}, {1u,0u,59u}, {17u,17u,46u}, {4294967295u,0u,33u},
        {0u,4294967295u,59u}, {0u,4u,4294967290u}
    };
    for (auto c : roots)
        if (affine_other_root(c.x,c.y) != c.want) {
            std::fprintf(stderr, "root control mismatch\n"); return 1;
        }
    struct ScaleCase { unsigned x, want; };
    const ScaleCase scales[] = {{0u,7u},{1u,9u},{17u,41u},{2147483648u,7u},{4294967295u,5u}};
    for (auto c : scales)
        if (affine_other_scale(c.x) != c.want) {
            std::fprintf(stderr, "scale control mismatch\n"); return 1;
        }
}
