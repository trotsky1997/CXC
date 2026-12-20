#include <simd>
#include <complex>
#include <limits>
#include <array>
namespace s=std::simd;
static_assert(__cpp_lib_simd_complex==202502L);
template<class T,int n> constexpr bool compare_math(){
    using C=std::complex<T>;
    using V=s::vec<C,n>;
    using R=s::vec<T,n>;
    R re([](int i){return T(.125*(i+1));});
    R im(T(.25));
    V v(re,im);
    auto close=[](C a,C b){
        if consteval {return a==b;}
        else {return std::abs(a-b)<=4*std::numeric_limits<T>::epsilon()*std::max(T(1),std::abs(b));}
    };
    for(int i=0;i<n;++i) {
        C z{re[i],im[i]};
        if(v[i]!=z||std::real(v)[i]!=re[i]||std::imag(v)[i]!=im[i]) return false;
        if(!close(std::abs(v)[i],std::abs(z)) || !close(std::arg(v)[i],std::arg(z)))return false;
        if(std::norm(v)[i]!=std::norm(z) || std::proj(v)[i]!=z || std::conj(v)[i]!=std::conj(z))return false;
        if((v/v)[i]!=z/z || (v*v)[i]!=z*z || !close(std::polar(re,im)[i],std::polar(re[i],im[i])))return false;
        if(!close(std::exp(v)[i],std::exp(z)))return false;
        if(!close(std::log(v)[i],std::log(z)))return false;
        if(!close(std::log10(v)[i],std::log10(z)))return false;
        if(!close(std::sqrt(v)[i],std::sqrt(z)))return false;
        if(!close(std::sin(v)[i],std::sin(z)))return false;
        if(!close(std::asin(v)[i],std::asin(z)))return false;
        if(!close(std::cos(v)[i],std::cos(z)))return false;
        if(!close(std::acos(v)[i],std::acos(z)))return false;
        if(!close(std::tan(v)[i],std::tan(z)))return false;
        if(!close(std::atan(v)[i],std::atan(z)))return false;
        if(!close(std::sinh(v)[i],std::sinh(z)))return false;
        if(!close(std::asinh(v)[i],std::asinh(z)))return false;
        if(!close(std::cosh(v)[i],std::cosh(z)))return false;
        if(!close(std::acosh(v)[i],std::acosh(z)))return false;
        if(!close(std::tanh(v)[i],std::tanh(z)))return false;
        if(!close(std::atanh(v)[i],std::atanh(z)))return false;
        if(!close(std::pow(v,v)[i],std::pow(z,z)))return false;
    }
    return true;
}
static_assert(compare_math<float,4>());
static_assert(compare_math<double,3>());
int main(){
    using V=s::vec<std::complex<double>,4>;
    using C=std::complex<double>;
    volatile double x=std::numeric_limits<double>::max()/2;
    V v(C(x,x));
    if((v/v)[2]!=C(1.,0.))return 1;
    if(!compare_math<float,4>() || !compare_math<double,3>())return 2;
    std::array<C,4> src{{{3,4},{5,12},{7,24},{0,1}}},out{};
    V from=s::unchecked_load<V>(src);
    s::unchecked_store(std::conj(from),out);
    for(int i=0;i<4;++i)if(out[i]!=std::conj(src[i]))return 3;
    return 0;
}
