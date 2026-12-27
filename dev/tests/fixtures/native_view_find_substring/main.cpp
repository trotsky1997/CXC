// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <type_traits>
using std::string_view;
constexpr string_view none{};
constexpr string_view overlap("ababa",5);
constexpr string_view bytes("x\0\xff\0y",5);
static_assert(none.find("")==0);
static_assert(none.find(none)==0);
static_assert(none.find("",1)==string_view::npos);
static_assert(none.find("x")==string_view::npos);
static_assert(overlap.find("aba")==0);
static_assert(overlap.find("aba",1)==2);
static_assert(overlap.find("aba",2)==2);
static_assert(overlap.find("aba",3)==string_view::npos);
static_assert(overlap.find("ababa")==0);
static_assert(overlap.find("ababax")==string_view::npos);
static_assert(overlap.find("b",2)==3);
static_assert(overlap.find("b",5)==string_view::npos);
static_assert(overlap.find("",5)==5);
static_assert(overlap.find("",6)==string_view::npos);
static_assert(overlap.find("",string_view::npos)==string_view::npos);
static_assert(overlap.find("a",string_view::npos)==string_view::npos);
static_assert(bytes.find(string_view("\0\xff\0",3))==1);
static_assert(bytes.find(string_view("\0",1),2)==3);
static_assert(bytes.find("\xff")==2);
static_assert(std::is_same<decltype(overlap.find("ab")),string_view::size_type>::value);
static_assert(noexcept(overlap.find("ab")));
static_assert(noexcept(overlap.find(overlap)));
std::size_t comment_end(string_view source,std::size_t p){
    // Actual original lexer search; caller has recognized opening /*.
    return source.find("*/",p+2);
}
int main(){
    const string_view comments("/*a**/ /*b*/",12);
    if(comment_end(comments,0)!=4||comment_end(comments,7)!=10||
       comment_end(string_view("/* missing"),0)!=string_view::npos||
       comment_end(string_view("/*/"),0)!=string_view::npos)return 1;
    const string_view raw("prefix)abcdefghijklmnop\"tail)abcdefghijklmnop\"");
    const string_view delimiter(")abcdefghijklmnop\"",18);
    if(raw.find(delimiter)!=6||raw.find(delimiter,7)!=28||
       raw.find(delimiter,29)!=string_view::npos||raw.find(delimiter,raw.size())!=string_view::npos)return 2;
    char source[8]={'a','b','a','b','a','\0',static_cast<char>(0xff),'z'};
    const string_view view(source,8);
    char pattern[3]={'a','b','a'};
    const string_view needle(pattern,3);
    if(view.data()!=source||view.find(needle)!=0||view.find(needle,1)!=2||
       view.find(needle,3)!=string_view::npos)return 3;
    if(view.find(string_view(source+5,2))!=5||
       view.find(string_view("\0\xff",2))!=5||view.find("\0\xff",3)!=3)return 4;
    pattern[1]='x';
    if(view.find(needle)!=string_view::npos)return 5;
    source[3]='x';
    if(view.find(needle)!=2||view.data()!=source||needle.data()!=pattern)return 6;
    if(view.find(string_view(nullptr,0),8)!=8||view.find("",9)!=string_view::npos||
       view.find(needle,string_view::npos)!=string_view::npos||
       string_view(nullptr,0).find(needle)!=string_view::npos)return 7;
    return 42;
}
