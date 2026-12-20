#include <memory>
using P = std::pointer_tag_pair<char*,4>;
constexpr bool f() {
    alignas(16) char a='Q';
    P p=P::from_overaligned<16>(&a, 9);
    return p.pointer()==&a && *p.pointer()=='Q' && p.tag()==9;
}
static_assert(f());
int main(){
    alignas(16) char a='Z';
    P p=P::from_overaligned<16>(&a,2);
    using Q=std::pointer_tag_pair<void*,3>;
    auto q=Q::from_tagged(p.tagged_pointer());
    return q.tag()!=2||q.pointer()!=&a;
}
