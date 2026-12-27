#include <cstring>
#include <type_traits>

static_assert(std::is_same<decltype(std::memchr(static_cast<void*>(nullptr),0,0)),void*>::value);
static_assert(std::is_same<decltype(std::memchr(static_cast<const void*>(nullptr),0,0)),const void*>::value);
static_assert(std::is_same<decltype(::memchr(static_cast<void*>(nullptr),0,0)),void*>::value);
static_assert(std::is_same<decltype(::memchr(static_cast<const void*>(nullptr),0,0)),const void*>::value);

int main() {
    unsigned char data[256];
    for (unsigned i=0;i<256;++i) data[i]=static_cast<unsigned char>(i);
    const unsigned char* view=data;
    // Every byte, every conversion of an out-of-range positive int,
    // both const and mutable public overloads; no NUL early termination.
    for (unsigned i=0;i<256;++i) {
        if (std::memchr(view,static_cast<int>(i),256)!=view+i) return 1;
        if (::memchr(data,static_cast<int>(i)+256,256)!=data+i) return 2;
    }
    if (std::memchr(view,-1,256)!=view+255) return 3;
    if (std::memchr(view,255,255)!=nullptr) return 4;
    if (::memchr(data,0,0)!=nullptr) return 5;
    if (::memchr(view,0,0)!=nullptr) return 6;
    char quoted[7]={'a',0,'\'','b','\'',static_cast<char>(0xff),'z'};
    const char* q=quoted;
    // Exact number-literal grammar search: first match includes a byte
    // after embedded NUL and excludes matching bytes beyond count.
    if (std::memchr(q,'\'',7)!=q+2) return 7;
    if (std::memchr(q,'\'',2)!=nullptr) return 8;
    if (std::memchr(q+3,'\'',4)!=q+4) return 9;
    void* match=std::memchr(quoted,'b',7);
    if (match!=quoted+3) return 10;
    *static_cast<char*>(match)='c';
    if (quoted[3]!='c'||std::memchr(q,'b',7)!=nullptr) return 11;
    return 42;
}
