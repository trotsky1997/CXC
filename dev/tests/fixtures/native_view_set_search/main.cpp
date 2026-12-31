// SPDX-License-Identifier: Apache-2.0
#include <string_view>
using std::string_view;
using std::size_t;
constexpr string_view nil{};
constexpr string_view text(" a\r\nb ");
static_assert(text.find_first_of("\r\n")==2);
static_assert(text.find_last_of("\r\n")==3);
static_assert(text.find_first_not_of(" \t")==1);
static_assert(text.find_first_of("\r\n",3)==3);
static_assert(text.find_last_of("\r\n",2)==2);
static_assert(text.find_first_not_of(" \t",5)==string_view::npos);
static_assert(text.find_first_of("")==string_view::npos);
static_assert(text.find_last_of("")==string_view::npos);
static_assert(text.find_first_not_of("",3)==3);
static_assert(text.find_first_of("a",string_view::npos)==string_view::npos);
static_assert(text.find_last_of("a",string_view::npos)==1);
static_assert(text.find_first_not_of("x",text.size())==string_view::npos);
static_assert(nil.find_first_of(nil)==string_view::npos);
static_assert(nil.find_last_of(nil)==string_view::npos);
static_assert(nil.find_first_not_of(nil)==string_view::npos);
static_assert(string_view("a\0b",3).find_first_of(string_view("\0",1))==1);
static_assert(string_view("a\0b",3).find_last_of("\0",string_view::npos,1)==1);
static_assert(string_view("a\0b",3).find_first_not_of("a\0",0,2)==2);
int main(int argc,char**) {
    if(argc==2) {
        string_view v("abc");const char* invalid=nullptr;
        return static_cast<int>(v.find_first_of(invalid));
    }
    if(argc==3) {
        string_view v("abc");
        return static_cast<int>(v.find_last_of("a",0,string_view::npos));
    }
    // Same literal set calls as the real original formatter, with actual
    // counted gaps (including NUL) instead of rewriting the original TU.
    const char gap[8]={' ','\t','x','\r','\n','\0',' ', 'y'};
    const string_view v(gap,8);
    if(v.find_first_of("\r\n")!=3||v.find_last_of("\r\n")!=4||
       v.find_first_not_of(" \t")!=2)return 1;
    if(v.find_first_of("\r\n",4)!=4||v.find_first_of("\r\n",5)!=string_view::npos||
       v.find_last_of("\r\n",3)!=3||v.find_last_of("\r\n",2)!=string_view::npos)return 2;
    if(v.find_first_of("\0",0,1)!=5||v.find_last_of("\0",string_view::npos,1)!=5||
       v.find_first_not_of(" \t",6,2)!=7)return 3;
    const string_view empty(nullptr,0);
    if(v.find_first_of(empty)!=string_view::npos||
       v.find_last_of(empty)!=string_view::npos||
       v.find_first_not_of(empty,5)!=5||
       v.find_first_not_of(empty,v.size())!=string_view::npos||
       empty.find_first_not_of(v)!=string_view::npos)return 4;
    if(v.find_first_of(nullptr,0,0)!=string_view::npos||
       v.find_last_of(nullptr,string_view::npos,0)!=string_view::npos||
       v.find_first_not_of(nullptr,0,0)!=0)return 5;
    const char all_member[2]={'a','b'};
    const string_view repeated("abba");
    if(repeated.find_first_not_of(string_view(all_member,2))!=string_view::npos||
       repeated.find_last_of("a",0)!=0||repeated.find_last_of("a",1000)!=3)return 6;
    char every[256];
    for(size_t i=0;i<256;++i)every[i]=static_cast<char>(i);
    const string_view bytes(every,256);
    // Exercise all possible byte values through scalar and counted
    // overloads, including NUL and high-bit bytes. No signed ordering.
    for(size_t i=0;i<256;++i) {
        const char c=every[i];
        if(bytes.find_first_of(c)!=i||bytes.find_last_of(c)!=i)return 7;
        if(bytes.find_first_not_of(c,i)!=(i==255?string_view::npos:i+1))return 8;
        if(bytes.find_first_of(&c,0,1)!=i||bytes.find_last_of(&c,string_view::npos,1)!=i||
           bytes.find_first_not_of(&c,i,1)!=(i==255?string_view::npos:i+1))return 9;
    }
    const char high[3]={static_cast<char>(255),0,static_cast<char>(128)};
    const string_view highset(high,3);
    if(bytes.find_first_of(highset)!=0||bytes.find_first_of(highset,1)!=128||
       bytes.find_last_of(highset)!=255||bytes.find_last_of(highset,200)!=128||
       bytes.find_first_not_of(highset)!=1)return 10;
    if(bytes.find_first_of(highset,256)!=string_view::npos||
       bytes.find_first_not_of(highset,string_view::npos)!=string_view::npos)return 11;
    if(bytes.data()!=every||bytes.size()!=256||highset.data()!=high||highset.size()!=3||
       v.data()!=gap||v.size()!=8)return 12;
    for(size_t i=0;i<256;++i)if(every[i]!=static_cast<char>(i))return 13;
    return 42;
}
