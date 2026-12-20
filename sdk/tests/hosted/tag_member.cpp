#include <memory>
struct Block { int head; int state; };
constexpr bool g() {
    Block b{1,5};
    auto k = std::pointer_tag_pair(&b.state, 2u);
    auto q = std::pointer_tag_pair(&b.state, 3u);
    return k.pointer() == &b.state && k.tag()==2 && k<q && k!=q;
}
static_assert(g());
int main(){return !g();}
