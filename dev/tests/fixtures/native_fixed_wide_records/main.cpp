// SPDX-License-Identifier: Apache-2.0
// Independent compiler boundary fixture; the CX production fixture uses the
// true DispatchError and Limits definitions separately.
enum class Tag : unsigned char {first,second};
struct Pair {Tag kind;unsigned long index;};
struct Quad {unsigned long a,b,c,d;};
int main(){
    Pair p{Tag::first,0x123456789abcdef0ul};
    Quad q{1ul,2ul,3ul,4ul};
    if(p.kind!=Tag::first||p.index!=0x123456789abcdef0ul||q.a!=1ul||q.b!=2ul||q.c!=3ul||q.d!=4ul)return 1;
    p.kind=Tag::second;p.index=0xfedcba9876543210ul;
    q.a=0x100000001ul;q.b=0x200000002ul;q.c=0x300000003ul;q.d=0x400000004ul;
    if(p.kind!=Tag::second||p.index!=0xfedcba9876543210ul||q.a!=0x100000001ul||q.b!=0x200000002ul||q.c!=0x300000003ul||q.d!=0x400000004ul)return 2;
    return 42;
}
