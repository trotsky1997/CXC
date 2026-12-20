#include <simd>
namespace s=std::simd;
using V=s::vec<int,5>;
constexpr bool check() {
    V v=s::iota<V>;
    auto m=(v%2 != 0);
    auto c=s::compress(v,m,-1);
    if(c[0]!=1 || c[1]!=3 || c[2]!=-1 || c[4]!=-1) return false;
    auto e=s::expand(c,m,V(9));
    if(e[1]!=1 || e[3]!=3 || e[0]!=9 || e[2]!=9) return false;
    auto a=s::compress(v>1,m,false);
    auto b=s::expand(a,m);
    return !a[0] && a[1] && !a[3] && !b[0] && !b[1] && b[3];
}
static_assert(check());
int main(){return !check();}
