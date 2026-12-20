#include <simd>
#include <type_traits>
#include <limits>
using V=std::simd::vec<double,4>;
using I=std::simd::rebind_t<int,V>;
static_assert(std::is_same_v<decltype(std::lround(V{})),std::simd::rebind_t<long,V>>);
constexpr bool numbers(){
    V x([](int i){return .25+i;});
    V y;I ex;
    auto f=std::frexp(x,&ex);
    auto m=std::modf(x,&y);
    if(!std::simd::all_of(std::ldexp(f,ex)==x))return false;
    if(!std::simd::all_of(std::isfinite(f)&&std::isgreater(x,0.)))return false;
    if(!std::simd::all_of(m==.25)||y[1]!=1)return false;
    for(int i=0;i<4;++i){
        if(std::pow(x,2.)[i]!=x[i]*x[i])return false;
        if(std::hypot(3.,4.,x)[i]!=std::hypot(3.,4.,x[i]))return false;
        if(std::lerp(1.,x,0.5)[i]!=std::lerp(1.,x[i],0.5))return false;
        if(std::fma(x,2.,1.)[i]!=2*x[i]+1)return false;
    }
    I q;
    auto r=std::remquo(x,1.,&q);
    return r[2]==.25&&q[2]==2;
}
static_assert(numbers());
int main(){
    if(!numbers())return 1;
    V y(std::numeric_limits<double>::quiet_NaN());
    if(!std::simd::all_of(std::isunordered(V(.25),y)))return 2;
    return 0;
}
