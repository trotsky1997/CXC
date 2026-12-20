#include <simd>
#include <array>
namespace s=std::simd;
using I=s::vec<int,4>;
constexpr bool check(){
    std::array<int,4> input={2,4,6,8};
    I reverse=3-s::iota<I>;
    auto x=s::unchecked_gather_from(input,reverse);
    if (x[0]!=8 || x[3]!=2) return false;
    I idx=reverse*2-1;
    auto p=s::partial_gather_from(input,idx);
    if (p[0]!=0 || p[1]!=8 || p[2]!=4 || p[3]!=0) return false;
    auto mask=(idx>0)&&(idx<4);
    auto q=s::unchecked_gather_from(input,mask,idx);
    if (!s::all_of(p==q)) return false;
    std::array<int,4> out={};
    s::partial_scatter_to(x,out,idx);
    if(out!=std::array{0,4,0,6}) return false;
    s::unchecked_scatter_to(x,out,reverse);
    if(out!=input) return false;
    s::unchecked_scatter_to(I(10),out,mask,idx);
    if(out!=std::array{2,10,6,10}) return false;
    auto r=s::partial_gather_from<s::vec<short,4>>(out,mask,idx,s::flag_convert);
    if(r[1]!=10 || r[0]!=0) return false;
    s::partial_scatter_to(x,out,mask,idx);
    return out==std::array{2,4,6,6};
}
static_assert(check());
int main(){return !check();}
