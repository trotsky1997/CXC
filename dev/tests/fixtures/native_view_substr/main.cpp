// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <stdexcept>
using std::string_view;
using std::size_t;
constexpr string_view empty{};
static_assert(empty.substr().empty());
static_assert(empty.substr(0,42).data()==nullptr);
static_assert(string_view("abc").substr(1)==string_view("bc"));
static_assert(string_view("abc").substr(1,1)==string_view("b"));
static_assert(string_view("abc").substr(3,42).empty());
static_assert(string_view("a\0b",3).substr(1,2)==string_view("\0b",2));
int main(int argc,char**) {
    char bytes[8]={' ','\t','x','\0',static_cast<char>(255),'\r','\n','y'};
    const string_view source(bytes,8);
    if(argc>1) {
        // Deliberately nonconstant invalid input: real typed exception
        // with exact diagnostic; never fallback or fail-stop.
        size_t invalid=source.size()+static_cast<size_t>(argc)-1;
        unsigned caught=0;
        try {
            const auto wrong=source.substr(invalid);
            return static_cast<int>(wrong.size());
        } catch(const std::out_of_range& e) {
            if(!(string_view(e.what())=="string_view::substr position out of range"))return 1;
            ++caught;
        }
        try {
            const string_view nil(nullptr,0);
            const auto wrong=nil.substr(invalid,0);
            return static_cast<int>(wrong.size());
        } catch(const std::logic_error& e) {
            if(!(string_view(e.what())=="string_view::substr position out of range"))return 2;
            ++caught;
        }
        if(caught!=2||source.data()!=bytes||source.size()!=8||bytes[2]!='x')return 3;
        return 42;
    }
    size_t pos=static_cast<size_t>(argc);
    const auto tail=source.substr(pos);
    const auto clipped=source.substr(2,1000);
    const auto exact=source.substr(3,2);
    const auto final=source.substr(source.size());
    const auto same=source.substr();
    const string_view nil(nullptr,0);
    const auto nil_tail=nil.substr(0,42);
    if(tail.data()!=bytes+1||tail.size()!=7||tail[0]!='\t')return 4;
    if(clipped.data()!=bytes+2||clipped.size()!=6||clipped[0]!='x')return 5;
    if(exact.data()!=bytes+3||exact.size()!=2||exact[0]!=0||
       exact[1]!=static_cast<char>(255))return 6;
    if(final.data()!=bytes+8||!final.empty()||nil_tail.data()!=nullptr||!nil_tail.empty())return 7;
    if(same.data()!=bytes||same.size()!=8||source.substr(1,string_view::npos).size()!=7)return 8;
    const auto p=source.find_last_of("\r\n");
    const auto suffix=source.substr(p+1);
    if(suffix.data()!=bytes+7||suffix.size()!=1||suffix[0]!='y')return 9;
    // A counted view observes caller mutation (no copied storage).
    bytes[3]='z';
    if(exact[0]!='z'||source[3]!='z'||source.data()!=bytes||source.size()!=8)return 10;
    return 42;
}
