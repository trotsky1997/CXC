// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <iterator>
#include <type_traits>
#include <string_view>
#include <string>
#include <vector>
#include <cstddef>
constexpr char counted[]={'\r','\n','\0','\n',static_cast<char>(0xff),'a','\r'};
static_assert(std::count(counted,counted+7,'\n')==2);
static_assert(std::count(counted,counted+7,'\r')==2);
static_assert(std::count(counted,counted+7,'\0')==1);
static_assert(std::count(counted,counted+7,static_cast<char>(0xff))==1);
static_assert(std::count(counted,counted,'a')==0);
static_assert(std::count(static_cast<const char*>(nullptr),static_cast<const char*>(nullptr),'\n')==0);
static_assert(std::is_same<decltype(std::count(counted,counted+7,'\n')),std::ptrdiff_t>::value);
int equality_calls=0,increment_calls=0,order=0;
struct Item {int id;int value;};
bool operator==(const Item& item,int value){
    ++equality_calls;order=order*10+item.id;return item.value==value;
}
struct Input {
    using difference_type=short;
    using value_type=Item;
    using pointer=const Item*;
    using reference=const Item&;
    using iterator_category=std::input_iterator_tag;
    const Item* pos;
    const Item& operator*() const {return *pos;}
    Input& operator++(){++increment_calls;++pos;return *this;}
};
bool operator!=(const Input& left,const Input& right){return left.pos!=right.pos;}
static_assert(std::is_same<decltype(std::count(Input{nullptr},Input{nullptr},7)),short>::value);
int byte_and_input(){
    // The formatter counts LF only, even for CRLF and counted NUL/high bytes.
    const char bytes[7]={'\n','\r','\n','\0',static_cast<char>(0xff),'\n','a'};
    const std::string_view view(bytes,7);
    if(std::count(view.begin(),view.end(),'\n')!=3||
       std::count(view.begin(),view.end(),'\r')!=1||
       std::count(view.begin(),view.end(),'\0')!=1||
       std::count(view.begin(),view.end(),static_cast<char>(0xff))!=1||
       std::count(view.begin()+1,view.begin()+4,'\n')!=1)return 1;
    const std::string_view empty;
    if(std::count(empty.begin(),empty.end(),'\n')!=0)return 2;
    const Item items[4]={{1,7},{2,3},{3,7},{4,0}};
    if(equality_calls||increment_calls||order)return 3;
    if(std::count(Input{items},Input{items+4},7)!=2)return 4;
    if(equality_calls!=4||increment_calls!=4||order!=1234)return 5;
    if(std::count(Input{items},Input{items},7)!=0||
       equality_calls!=4||increment_calls!=4||order!=1234)return 6;
    return 42;
}
int owned_arguments(){
    // Exact real command argument pattern from CX diagnostic/link.
    std::vector<std::string> args;
    args.push_back(std::string("--backend=native"));
    args.push_back(std::string("-o"));
    args.push_back(std::string("out"));
    args.push_back(std::string("--backend=native"));
    const auto cap=args.capacity();const auto* data=args.data();
    if(std::count(args.begin(),args.end(),"-o")!=1||
       std::count(args.begin(),args.end(),"--backend=native")!=2||
       std::count(args.begin(),args.end(),"missing")!=0)return 7;
    const std::string target("out");
    if(std::count(args.begin(),args.end(),target)!=1||args.size()!=4||
       args.capacity()!=cap||args.data()!=data||args[0]!="--backend=native"||
       args[1]!="-o"||args[2]!="out"||args[3]!="--backend=native")return 8;
    const std::vector<std::string>& const_args=args;
    if(std::count(const_args.begin(),const_args.end(),"-o")!=1)return 9;
    return 42;
}
int main(int argc,char**){return argc==1?byte_and_input():owned_arguments();}
