#include <charconv>
#include <string_view>
#include <limits>
static_assert(__cpp_lib_to_chars>=202606);
int main() {
    auto verify=[](auto x,std::string_view expected) {
        char buf[64];
        auto r=std::to_chars(buf,buf+sizeof buf,x);
        if (!r || std::string_view(buf,r.ptr)!=expected) return false;
        decltype(x) result;
        auto parsed=std::from_chars(buf,r.ptr,result);
        return parsed && parsed.ptr==r.ptr && result==x;
    };
    if (!verify(0.0001,"0.0001") || !verify(0.00001,"1e-05") || !verify(-0.0001f,"-0.0001")) return 1;
    if (!verify(1e5,"100000") || !verify(1e6f,"1000000") || !verify(1e7f,"1e+07")) return 2;
    if (!verify(1e15,"1000000000000000") || !verify(-1e16,"-1e+16")) return 3;
    if (!verify(-0.0,"-0e+00") || !verify(0.f,"0e+00") || !verify(1e19L,"1e+19")) return 4;
    auto f=static_cast<std::to_chars_result (*)(char*,char*,double) noexcept>(std::to_chars);
    char buf[5];
    auto r=f(buf,buf+5,1e5);
    if (r.ec!=std::errc::value_too_large || r.ptr!=buf+5) return 5;
    auto explicit_fmt=std::to_chars(buf,buf+5,1e5,std::chars_format::scientific);
    if (!explicit_fmt || std::string_view(buf,explicit_fmt.ptr)!="1e+05") return 6;
#ifdef __STDCPP_FLOAT16_T__
    if (!verify(_Float16(1000),"1e+03") || !verify(_Float16(100),"100")) return 7;
#endif
}
