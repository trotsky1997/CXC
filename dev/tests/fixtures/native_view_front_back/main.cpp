// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <type_traits>
using std::string_view;
constexpr string_view single("\0",1);
constexpr string_view text("\n\0\xff",3);
static_assert(single.front()=='\0');
static_assert(single.back()=='\0');
static_assert(text.front()=='\n');
static_assert(text.back()==static_cast<char>(0xff));
static_assert(std::is_same<decltype(text.front()),const char&>::value);
static_assert(std::is_same<decltype(text.back()),const char&>::value);
static_assert(noexcept(text.front()));
static_assert(noexcept(text.back()));
bool token_plus(string_view prev,string_view now){
    return !prev.empty()&&!now.empty()&&prev.back()=='+'&&now.front()=='+';
}
int main(int argc,char**){
    // Runtime args choose separate contained invalid invocations.
    if(argc==2){const string_view empty(nullptr,0);return empty.front();}
    if(argc==3){const string_view empty(nullptr,0);return empty.back();}
    char bytes[4]={'\n','\0','x',static_cast<char>(0xff)};
    const string_view view(bytes,4);
    const char& first=view.front();
    const char& last=view.back();
    if(&first!=bytes||&last!=bytes+3||first!='\n'||last!=static_cast<char>(0xff))return 1;
    const string_view nul(bytes+1,1);
    if(&nul.front()!=bytes+1||&nul.back()!=bytes+1||nul.front()!='\0'||nul.back()!='\0')return 2;
    bytes[0]='+';bytes[3]='\0';
    if(first!='+'||last!='\0'||&view.front()!=bytes||&view.back()!=bytes+3)return 3;
    const string_view prefix(bytes,1);
    if(!token_plus(prefix,prefix)||token_plus(view,prefix)||
       token_plus(string_view{},prefix)||token_plus(prefix,string_view{}))return 4;
    bytes[3]='+';
    if(!token_plus(view,prefix)||last!='+'||nul.front()!='\0')return 5;
    return 42;
}
