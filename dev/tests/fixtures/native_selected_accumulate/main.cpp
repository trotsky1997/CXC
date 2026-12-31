// SPDX-License-Identifier: Apache-2.0
#include <numeric>
#include <string>
#include <vector>
#include <map>
#include <cx/native_output.hpp>

struct ReverseTokenCursor {
    const std::string* boundary;
    bool operator!=(const ReverseTokenCursor& other) const noexcept {return boundary!=other.boundary;}
    const std::string& operator*() const noexcept{return *(boundary-1);}
    ReverseTokenCursor& operator++() noexcept{--boundary;return *this;}
};
struct State {int value;};
struct Fold {
    State operator()(State&& state,int value) const noexcept {
        state.value=state.value*10+value;
        return std::move(state);
    }
};
struct Stop{int value;};
int main() {
    int input[]={1,2,3,4};
    int count=0;
    int order=std::accumulate(input,input+4,0,[&](int a,int b){++count;return a*10+b;});
    if(order!=1234||count!=4)return 1;
    if(std::accumulate(input,input,17,[&](int a,int b){++count;return a+b;})!=17||count!=4)return 2;
    double times[]={0.5,1.25,2.5};
    if(std::accumulate(times,times+3,0.)!=4.25||std::accumulate(times,times+3,0)!=3)return 3;
    if(std::accumulate(input,input+4,State{0},Fold{}).value!=1234)return 4;
    int stops=0;
    try {
        (void)std::accumulate(input,input+4,0,[&](int a,int b){++stops;if(b==3)throw Stop{b};return a+b;});
        return 5;
    } catch(const Stop& value){if(value.value!=3||stops!=3)return 6;}
    if(input[0]!=1||input[1]!=2||input[2]!=3||input[3]!=4)return 7;
    std::vector<std::string> tokens;
    tokens.push_back(std::string("root"));tokens.push_back(std::string("leaf"));
    std::size_t forward_calls=0,reverse_calls=0;
    auto forward=std::accumulate(tokens.begin(),tokens.end(),std::string{},[&](const std::string& a,const std::string& b){
        ++forward_calls;return a+'/'+b;
    });
    auto reverse=std::accumulate(ReverseTokenCursor{tokens.end()},ReverseTokenCursor{tokens.begin()},std::string{},[&](const std::string& a,const std::string& b){
        ++reverse_calls;return a+'/'+b;
    });
    if(forward!="/root/leaf"||reverse!="/leaf/root"||forward_calls!=2||reverse_calls!=2)return 8;
    std::size_t index=0;
    std::size_t array_bytes=std::accumulate(input,input+4,std::size_t(0),[&](std::size_t total,const int& el){
        return total+(index++)+static_cast<std::size_t>(el);
    });
    if(array_bytes!=16||index!=4)return 9;
    std::map<int,int> fields;
    fields.emplace(2,20);fields.emplace(1,10);
    std::size_t field_calls=0;
    const auto& read_fields=fields;
    auto object_bytes=std::accumulate(read_fields.begin(),read_fields.end(),std::size_t(0),[&](std::size_t total,const std::pair<const int,int>& entry){
        ++field_calls;return total+static_cast<std::size_t>(entry.first+entry.second);
    });
    if(object_bytes!=33||field_calls!=2)return 10;
    auto& out=cx::native::standard_output();
    out.text("fold:").signed_decimal(order).text(" calls:").signed_decimal(count)
       .text(" reverse:").write(reverse.data(),reverse.size()).text(" index:").unsigned_decimal(index)
       .text(" fields:").unsigned_decimal(field_calls).text(" stop:").signed_decimal(stops).character('\n').flush();
    return out.good()?42:11;
}
