// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <type_traits>
using std::string_view;
constexpr string_view nil{};
constexpr string_view text("\xef\xbb\xbf\0a\xff",6);
static_assert(nil.starts_with(""));
static_assert(nil.starts_with(nil));
static_assert(!nil.starts_with("a"));
static_assert(text.starts_with(""));
static_assert(text.starts_with("\xef\xbb\xbf"));
static_assert(text.starts_with(string_view("\xef\xbb\xbf\0",4)));
static_assert(text.starts_with(text));
static_assert(text.starts_with("\xef\xbb"));
static_assert(!text.starts_with(string_view("\xef\xbb\xbf\0a\xffx",7)));
static_assert(!text.starts_with(string_view("\xef\xbb\xbf\0b",5)));
static_assert(!text.starts_with(string_view("\0",1)));
static_assert(!text.starts_with("a"));
static_assert(!string_view("\xef\xbb",2).starts_with("\xef\xbb\xbf"));
static_assert(std::is_same<decltype(text.starts_with("x")),bool>::value);
static_assert(noexcept(text.starts_with("x")));
static_assert(noexcept(text.starts_with(text)));
bool preserves_bom(string_view old){return old.starts_with("\xef\xbb\xbf");}
int main(){
    char bytes[7]={static_cast<char>(0xef),static_cast<char>(0xbb),static_cast<char>(0xbf),
        '\0','a',static_cast<char>(0xff),'x'};
    const string_view old(bytes,7);
    if(old.data()!=bytes||!preserves_bom(old)||!old.starts_with(string_view(bytes,0)))return 1;
    if(!old.starts_with(string_view(bytes,4))||!old.starts_with(string_view(bytes,7))||
       !old.starts_with(string_view(nullptr,0)))return 2;
    char prefix[6]={static_cast<char>(0xef),static_cast<char>(0xbb),static_cast<char>(0xbf),
        '\0','a',static_cast<char>(0xff)};
    if(!old.starts_with(string_view(prefix,6))||!old.starts_with(prefix))return 3;
    prefix[4]='b';
    if(old.starts_with(string_view(prefix,6))||!old.starts_with(prefix)||
       old.starts_with(string_view(prefix,0))!=true)return 4;
    if(preserves_bom(string_view(bytes,2))||preserves_bom(string_view(bytes+1,6))||
       preserves_bom(string_view(nullptr,0)))return 5;
    bytes[2]='z';
    if(preserves_bom(old)||old.data()!=bytes||!old.starts_with(string_view(bytes,3)))return 6;
    if(!string_view("\xff",1).starts_with(string_view("\xff",1))||
       string_view("\0x",2).starts_with("x")||!string_view("\0x",2).starts_with(string_view("\0",1)))return 7;
    return 42;
}
