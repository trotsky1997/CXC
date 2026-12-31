// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <type_traits>
using std::string_view;
constexpr string_view nil{};
constexpr string_view text("a\n\0\xff\n",5);
static_assert(text.find('a')==0);
static_assert(text.find('\n')==1);
static_assert(text.find('\n',2)==4);
static_assert(text.find('\n',4)==4);
static_assert(text.find('\n',5)==string_view::npos);
static_assert(text.find('\n',6)==string_view::npos);
static_assert(text.find('\n',string_view::npos)==string_view::npos);
static_assert(text.find('\0')==2);
static_assert(text.find('\0',3)==string_view::npos);
static_assert(text.find(static_cast<char>(0xff))==3);
static_assert(text.find(static_cast<char>(0xff),4)==string_view::npos);
static_assert(text.find('z')==string_view::npos);
static_assert(nil.find('\0')==string_view::npos);
static_assert(nil.find('\n',string_view::npos)==string_view::npos);
static_assert(std::is_same<decltype(text.find('a')),string_view::size_type>::value);
static_assert(noexcept(text.find('a')));
bool ends_line(string_view s){return s.find('\n')!=string_view::npos;}
int main(){
    // Actual formatter line311 query, including counted NUL/high bytes.
    char gap[8]={'\r','\0','\n',static_cast<char>(0xff),'x','\n','\0','\r'};
    const string_view view(gap,8);
    if(view.data()!=gap||!ends_line(view)||view.find('\n')!=2||
       view.find('\n',3)!=5||view.find('\n',6)!=string_view::npos)return 1;
    if(view.find('\0')!=1||view.find('\0',2)!=6||view.find('\0',7)!=string_view::npos||
       view.find(static_cast<char>(0xff))!=3||view.find(static_cast<char>(0xff),4)!=string_view::npos)return 2;
    if(view.find('\r')!=0||view.find('\r',1)!=7||view.find('x',4)!=4||
       view.find('x',5)!=string_view::npos)return 3;
    if(view.find('\n',view.size())!=string_view::npos||
       view.find('\n',view.size()+1)!=string_view::npos||
       view.find('\n',string_view::npos)!=string_view::npos)return 4;
    const string_view empty(nullptr,0);
    if(ends_line(empty)||empty.find('\0')!=string_view::npos||
       empty.find('\0',1)!=string_view::npos)return 5;
    // Borrowed view sees mutation; the search does not make an owner copy.
    gap[2]='z';
    if(view.find('\n')!=5||view.find('z')!=2||view.data()!=gap)return 6;
    gap[5]='z';
    if(ends_line(view)||view.find('\n')!=string_view::npos)return 7;
    return 42;
}
