// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned tail_sum(unsigned n,unsigned acc) {
    if(n==0u) return acc;
    return tail_sum(n-1u,acc+n);
}
extern "C" unsigned additive_sum(unsigned n) {
    if(n==0u) return 5u;
    return n+additive_sum(n-1u);
}
// A recursive child reads an ancestor's live stack object.
// Reusing the frame for this recursive call would alter its identity.
extern "C" unsigned frame_tail(unsigned n,const unsigned* prior) {
    unsigned current=n+10u;
    if(n==0u) return *prior;
    return frame_tail(n-1u,&current);
}
