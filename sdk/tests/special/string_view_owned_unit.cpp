// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <string>
#include <format>
#include <array>
#include <ranges>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::string_view_literals;
struct FoldTraits:std::char_traits<char>{
    static constexpr char fold(char c){return c>='A' && c<='Z'?char(c-'A'+'a'):c;}
    static constexpr bool eq(char a,char b){return fold(a)==fold(b);}
    static constexpr bool lt(char a,char b){return fold(a)<fold(b);}
    static constexpr int compare(const char* a,const char* b,std::size_t n){
        for(std::size_t i=0;i<n;++i){if(lt(a[i],b[i]))return -1;if(lt(b[i],a[i]))return 1;}return 0;
    }
};
constexpr bool constexpr_view(){
    auto value="abcaab"sv;
    if(value.find("aa")!=3 || value.rfind("ab")!=4 || value.find_first_not_of("ab")!=2)return false;
    value.remove_prefix(1);value.remove_suffix(1);
    return value=="bcaa" && value.substr(1,2)=="ca" && value.starts_with('b') && value.ends_with("aa");
}
static_assert(constexpr_view());
static_assert(std::is_trivially_copyable_v<std::string_view>);
static_assert(std::ranges::borrowed_range<std::string_view>);
static_assert(std::ranges::view<std::string_view>);
static_assert(!std::is_constructible_v<std::string_view,std::nullptr_t>);
int main(){
    std::string_view empty;
    expect(empty.empty() && empty.data()==nullptr && empty.begin()==empty.end());
    expect(empty.substr().empty() && empty.compare("")==0 && empty.copy(nullptr,0)==0);
    expect(empty.find("")==0 && empty.rfind("")==0 && empty.find('x')==std::string_view::npos);
    auto text="abcaab"sv;
    expect(text.find_first_of("xz")==std::string_view::npos);
    expect(text.find_last_of("bc")==5 && text.find_last_not_of("ab")==2);
    expect(text.find("",6)==6 && text.find("",7)==std::string_view::npos && text.rfind("")==6);
    expect(text.find_first_not_of("")==0 && text.find_last_not_of("")==5);
    expect(text.compare(1,2,"bc")==0 && text.compare(0,2,"abc",2)==0);
    char copied[4]={'#','#','#','#'};
    expect(text.copy(copied,3,1)==3 && copied[0]=='b' && copied[2]=='a' && copied[3]=='#');
    const char embedded[]={'a','\0','b','\0'};
    std::string_view binary(embedded,3);
    expect(binary.size()==3 && binary.find('\0')==1 && binary.ends_with(std::string_view(embedded+1,2)));
    std::string owner(binary);
    std::string_view borrowed=owner;
    expect(borrowed.data()==owner.data() && borrowed==binary);
    std::array<char,3> chars{'x','y','z'};
    std::string_view from_range(chars);
    expect(from_range=="xyz");
    std::string_view from_iter(chars.begin()+1,chars.end());
    expect(from_iter=="yz");
    std::basic_string_view<char,FoldTraits> folded("aBc");
    expect(folded.compare("ABC")==0 && folded.find('B')==1 && folded.find("BC")==1);
    expect(u"wide"sv.size()==4 && U"scalar"sv.substr(1)==U"calar" && u8"utf8"sv.starts_with(u8"utf"));
    expect(std::format("{}:{}","CX"sv,42)=="CX:42");
    auto reverse=text|std::views::reverse;
    expect(*reverse.begin()=='b');
    expect(("a"sv<=>"b"sv)<0 && "CX"=="CX"sv);
    return finish();
}
