#include <atomic>
struct Segment {
 unsigned key:5;
 unsigned tail:2;
 int i;
 friend bool operator==(Segment,Segment) = delete;
};
struct Pointer {int *p; unsigned char y;};
struct Padded {int a; char b;};
constexpr bool verify(){
    int a=1,b=2;
    std::atomic<Segment> seg(Segment{5,1,14});
    Segment t{6,1,14};
    if(seg.compare_exchange_weak(t,Segment{0,0,1})||t.key!=5)return false;
    if(!seg.compare_exchange_strong(t,Segment{1,2,3}))return false;
    std::atomic<Padded> x(Padded{1,2});
    Padded p{1,3};
    if(x.compare_exchange_strong(p,Padded{}) || p.b!=2)return false;
    if(!x.compare_exchange_strong(p,Padded{4,0}))return false;
    std::atomic<Pointer> y(Pointer{&a,2});
    Pointer q{&b,2};
    if(y.compare_exchange_strong(q,Pointer{})||q.p!=&a)return false;
    return y.compare_exchange_weak(q,Pointer{&b,3})&&y.load().p==&b;
}
static_assert(verify());
