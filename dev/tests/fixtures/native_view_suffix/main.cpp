// SPDX-License-Identifier: Apache-2.0
#include "codec_padding.hpp"
#include <string_view>
using std::string_view;
constexpr string_view zero{};
static_assert(zero.ends_with(string_view{}));
static_assert(!zero.ends_with("x"));
static_assert(string_view("abc").ends_with("bc"));
static_assert(!string_view("abc").ends_with("abcd"));
static_assert(string_view("a\0b",3).ends_with(string_view("\0b",2)));
static_assert(cx::codec_detail::base64_padding("Zg==")==2);
static_assert(cx::codec_detail::base64_padding("Zm8=")==1);
static_assert(cx::codec_detail::base64_padding("Zm9v")==0);
int main(int argc,char**) {
    if(argc>1){string_view v;const char* invalid=nullptr;return v.ends_with(invalid)?1:2;}
    const char bytes[5]={'q','a',0,static_cast<char>(255),'b'};
    const char suffix[3]={0,static_cast<char>(255),'b'};
    const char mismatch[3]={0,static_cast<char>(128),'b'};
    const string_view data(bytes,5), tail(suffix,3);
    if(!data.ends_with(tail)||data.ends_with(string_view(mismatch,3)))return 1;
    if(!data.ends_with(string_view(bytes+2,3))||!data.ends_with(data))return 2;
    if(!data.ends_with("b")||data.ends_with("ab")||data.ends_with("longer"))return 3;
    const string_view empty(nullptr,0);
    if(!empty.ends_with(string_view{})||!empty.ends_with("")||empty.ends_with("b"))return 4;
    if(!data.ends_with(string_view{})||!data.ends_with(""))return 5;
    if(data.ends_with(string_view(bytes,4))||string_view(bytes,2).ends_with(tail))return 6;
    const char* examples[]={"","=","==","Zm8=","Zg==","Zm9v","Zg=A","Zg===","Zg==x"};
    const unsigned pads[]={0,1,2,1,2,0,0,2,0};
    for(unsigned i=0;i<9;++i)
        if(cx::codec_detail::base64_padding(examples[i])!=pads[i])return 7;
    const char embedded_pad[4]={'A',0,'=','='};
    if(cx::codec_detail::base64_padding(string_view(embedded_pad,4))!=2)return 8;
    if(data.data()!=bytes||data.size()!=5)return 9;
    return 42;
}
