// SPDX-License-Identifier: Apache-2.0
import std;
using namespace std::string_view_literals;
std::expected<int,std::string_view> integer(std::string_view text){
    int value=0;
    auto read=std::from_chars(text.data(),text.data()+text.size(),value);
    if(read.ec!=std::errc{} || read.ptr!=text.data()+text.size())return std::unexpected("invalid"sv);
    return value;
}
int main(){
    auto good=integer("42"sv).transform([](int n){return n*2;});
    auto bad=integer("42x"sv);
    if(good!=84 || bad || bad.error()!="invalid"sv)return 1;
    char bytes[8]{};
    auto written=std::to_chars(bytes,bytes+8,*good);
    if(written.ec!=std::errc{} || std::string_view(bytes,written.ptr-bytes)!="84"sv)return 2;
    if(std::format("{}:{}","CX"sv,*good)!="CX:84")return 3;
    std::expected<void,int> done;
    if(!done.and_then([]{return std::expected<int,int>(1);}))return 4;
    return 0;
}
