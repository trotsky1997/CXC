#include <simd>
#include <bit>
namespace s=std::simd;
using V=s::vec<unsigned,4>;
using I=s::vec<int,4>;
constexpr auto u=s::iota<V> + V(1u);
constexpr auto m=V(5u);
static_assert(std::bit_reverse(u)[0]==(1u<<31));
static_assert(std::bit_repeat(u,4)[0]==0x11111111u);
static_assert(s::bit_compress(u,m)[3]==2u && s::bit_expand(u,5)[1]==4u);
static_assert(std::bit_expand(std::bit_compress(u,5u),m)[3]==4u);
static_assert(std::shl(u,s::iota<I>)[3]==32u);
static_assert(s::shr(u,-2)[2]==12u);
static_assert(s::shr(I(-2),I(32))[0]==-1);
int main(int argc,char**) {
    auto x=u*V(static_cast<unsigned>(argc));
    for (int k=-33;k<=33;++k) {
        auto a=s::shl(x,k); auto b=std::shr(x,I(k));
        for(int i=0;i<4;++i)
            if (a[i]!=std::shl(x[i],k)||b[i]!=std::shr(x[i],k)) return 1;
    }
}
