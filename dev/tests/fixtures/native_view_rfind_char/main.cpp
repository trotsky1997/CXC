// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <type_traits>
using std::string_view;
constexpr string_view nil{};
constexpr string_view text("a\n\0\xff\n",5);
static_assert(text.rfind('a')==0);
static_assert(text.rfind('\n')==4);
static_assert(text.rfind('\n',2)==1);
static_assert(text.rfind('\n',1)==1);
static_assert(text.rfind('\n',0)==string_view::npos);
static_assert(text.rfind('\n',4)==4);
static_assert(text.rfind('\n',5)==4);
static_assert(text.rfind('\n',6)==4);
static_assert(text.rfind('\n',string_view::npos)==4);
static_assert(text.rfind('\0')==2);
static_assert(text.rfind('\0',1)==string_view::npos);
static_assert(text.rfind(static_cast<char>(0xff))==3);
static_assert(text.rfind(static_cast<char>(0xff),2)==string_view::npos);
static_assert(text.rfind('z')==string_view::npos);
static_assert(nil.rfind('\0')==string_view::npos);
static_assert(nil.rfind('\n',string_view::npos)==string_view::npos);
static_assert(std::is_same<decltype(text.rfind('a')),string_view::size_type>::value);
static_assert(noexcept(text.rfind('a')));
std::size_t advance_column(std::size_t column,string_view s){
    // Exact current formatter reverse-line query and column arithmetic.
    const auto last=s.rfind('\n');
    if(last==string_view::npos)column+=s.size();
    else column=s.size()-last-1;
    return column;
}
int main(){
    char gap[8]={'\r','\0','\n',static_cast<char>(0xff),'x','\n','\0','\r'};
    const string_view view(gap,8);
    if(view.data()!=gap||view.rfind('\n')!=5||
       view.rfind('\n',4)!=2||view.rfind('\n',1)!=string_view::npos)return 1;
    if(view.rfind('\0')!=6||view.rfind('\0',5)!=1||view.rfind('\0',0)!=string_view::npos||
       view.rfind(static_cast<char>(0xff))!=3||view.rfind(static_cast<char>(0xff),2)!=string_view::npos)return 2;
    if(view.rfind('\r')!=7||view.rfind('\r',6)!=0||view.rfind('x',4)!=4||
       view.rfind('x',3)!=string_view::npos)return 3;
    if(view.rfind('\n',view.size())!=5||
       view.rfind('\n',view.size()+1)!=5||
       view.rfind('\n',string_view::npos)!=5)return 4;
    const string_view empty(nullptr,0);
    if(empty.rfind('\0')!=string_view::npos||
       empty.rfind('\0',1)!=string_view::npos||advance_column(11,empty)!=11)return 5;
    if(advance_column(11,view)!=2||advance_column(11,string_view(gap,2))!=13||
       advance_column(11,string_view(gap,6))!=0)return 6;
    gap[5]='z';
    if(view.rfind('\n')!=2||view.rfind('z')!=5||view.data()!=gap||advance_column(11,view)!=5)return 7;
    gap[2]='z';
    if(view.rfind('\n')!=string_view::npos||advance_column(11,view)!=19)return 8;
    return 42;
}
