// SPDX-License-Identifier: Apache-2.0
#include <new>
#include <cstddef>

static int live=0;
static int constructed=0;
static int throw_at=-1;
struct Scalar {
    int value;
    explicit Scalar(int v):value(v) {
        if(v<0)throw 31;
        ++live;
    }
    ~Scalar() noexcept {--live;}
};
// No user-provided or nontrivial destructor: the actual Arena's
// permitted default-constructed array shape, with visible construction.
struct Item {
    int value;
    Item():value(++constructed) {
        if(constructed==throw_at)throw 73;
    }
};

static bool outside(const unsigned char* bytes,std::size_t begin,std::size_t extent,std::size_t all)
{
    for(std::size_t i=0;i<all;++i)
        if((i<begin||i>=begin+extent)&&bytes[i]!=0xa5u)return false;
    return true;
}
static void reset(unsigned char* bytes,std::size_t count)
{
    for(std::size_t i=0;i<count;++i)bytes[i]=0xa5u;
}

int main()
{
    alignas(16) unsigned char bytes[64];
    reset(bytes,sizeof(bytes));
    void* place=bytes+16;
    Scalar* p=new(place) Scalar(42);
    if(static_cast<void*>(p)!=place||p->value!=42||live!=1||
       !outside(bytes,16,sizeof(Scalar),sizeof(bytes)))return 1;
    p->~Scalar();
    if(live!=0)return 2;
    reset(bytes,sizeof(bytes));
    try { (void)new(place) Scalar(-1);return 3; }
    catch(int why){if(why!=31||live!=0||!outside(bytes,16,sizeof(Scalar),sizeof(bytes)))return 4;}

    // Nonallocating placement array with genuinely runtime count.
    reset(bytes,sizeof(bytes));constructed=0;throw_at=-1;
    std::size_t count=static_cast<std::size_t>(live+3);
    Item* a=new(place) Item[count];
    if(static_cast<void*>(a)!=place||constructed!=3||a[0].value!=1||
       a[1].value!=2||a[2].value!=3||
       !outside(bytes,16,sizeof(Item)*count,sizeof(bytes)))return 5;

    // A failed trivial-destructor array may have constructed preceding
    // elements, but no cookie/overrun or deallocation of caller storage.
    reset(bytes,sizeof(bytes));constructed=0;throw_at=2;
    try {(void)new(place) Item[count];return 6;}
    catch(int why){if(why!=73||constructed!=2||
       !outside(bytes,16,sizeof(Item)*count,sizeof(bytes)))return 7;}
    // Recover in precisely the same live caller-owned storage.
    constructed=0;throw_at=-1;
    a=new(place) Item[count];
    if(static_cast<void*>(a)!=place||a[2].value!=3||
       !outside(bytes,16,sizeof(Item)*count,sizeof(bytes)))return 8;
    // Existing selected allocation exceptions have real type declarations;
    // no new nothrow/over-alignment/general heap fallback is advertised.
    return 42;
}
