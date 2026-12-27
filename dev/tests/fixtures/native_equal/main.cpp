// Selected finite equal; both cursor operations and the predicate are counted.
#include <algorithm>
#include <cstdint>

template<class T> struct Cursor {
    const T* at;
    unsigned* reads;
    unsigned* steps;
    const T& operator*() const { ++*reads; return *at; }
    Cursor& operator++() { ++*steps; ++at; return *this; }
    bool operator!=(const Cursor& other) const {return at!=other.at;}
};
struct Counts {
    unsigned left_reads=0, right_reads=0, left_steps=0, right_steps=0, predicates=0;
    bool exact(unsigned reads,unsigned steps,unsigned calls) const {
        return left_reads==reads&&right_reads==reads&&left_steps==steps&&
               right_steps==steps&&predicates==calls;
    }
};
struct Unit { char32_t code_point; uint8_t combining_class; };
struct MarkEquals {
    unsigned* calls;
    bool operator()(char32_t mark,Unit unit) const {
        ++*calls;
        return mark==unit.code_point;
    }
};

int main() {
    const unsigned char bytes[]={0,1,255,128,7};
    int expected[]={0,1,255,128,7};
    if (!std::equal(bytes,bytes+5,expected)) return 1;
    Counts c;
    Cursor<unsigned char> left{bytes,&c.left_reads,&c.left_steps};
    Cursor<unsigned char> end{bytes+5,&c.left_reads,&c.left_steps};
    Cursor<int> right{expected,&c.right_reads,&c.right_steps};
    expected[2]=254;
    if (std::equal(left,end,right)||!c.exact(3,2,0)||expected[2]!=254) return 2;
    expected[2]=255;
    c=Counts{};
    if (!std::equal(left,end,right)||!c.exact(5,5,0)) return 3;
    c=Counts{};
    Cursor<int> right_end{expected+5,&c.right_reads,&c.right_steps};
    if (!std::equal(end,end,right_end)||!c.exact(0,0,0)) return 4;

    // Same mark/normalized-unit comparison shape as original Unicode
    // NfcCheck after it checks second range length and starter identity.
    const char32_t marks[]={0x0301,0x0323,0x0300};
    Unit units[]={{0x0301,230},{0x0323,220},{0x0300,230}};
    c=Counts{};
    Cursor<char32_t> first{marks,&c.left_reads,&c.left_steps};
    Cursor<char32_t> last{marks+3,&c.left_reads,&c.left_steps};
    Cursor<Unit> normalized{units,&c.right_reads,&c.right_steps};
    MarkEquals pred{&c.predicates};
    if (!std::equal(first,last,normalized,pred)||!c.exact(3,3,3)) return 5;
    c=Counts{};
    units[1].code_point=0x0304;
    if (std::equal(first,last,normalized,pred)||!c.exact(2,1,2)) return 6;
    c=Counts{};
    Cursor<Unit> normalized_end{units+3,&c.right_reads,&c.right_steps};
    if (!std::equal(last,last,normalized_end,pred)||!c.exact(0,0,0)) return 7;
    if (units[0].code_point!=0x0301||units[1].code_point!=0x0304||
        units[2].code_point!=0x0300||units[1].combining_class!=220||
        bytes[2]!=255||expected[2]!=255) return 8;
    return 42;
}
