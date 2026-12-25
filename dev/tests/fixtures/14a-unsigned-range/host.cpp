// SPDX-License-Identifier: Apache-2.0
#include <climits>
#include <cstdio>
extern "C" void bounded_range(volatile unsigned*);
extern "C" void wrapping_range(volatile unsigned*);
int main()
{
    static_assert(UINT_MAX==4294967295u);
    unsigned a[75],b[75];
    for(unsigned& v:a) v=999u;
    for(unsigned& v:b) v=999u;
    bounded_range(a+1);
    wrapping_range(b+1);
    if(a[0]!=999u || a[74]!=999u || b[0]!=999u || b[74]!=999u) return 1;
    unsigned expected=3u, wrap=4294967295u;
    // Independent recurrence oracle, not a second compilation of the probe.
    for(unsigned k=1;k<=73;++k) {
        if(a[k]!=expected || b[k]!=wrap) {
            std::fprintf(stderr,"range mismatch at %u: %u, %u\n",k,a[k],b[k]); return 2;
        }
        ++expected;
        ++wrap;
    }
}
