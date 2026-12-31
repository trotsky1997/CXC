// SPDX-License-Identifier: Apache-2.0
#include <exception>
#include <utility>
struct Prefix {int padding;};
struct Value {int result;};
struct Data:Prefix,Value {
    int* live;
    explicit Data(int* n):Prefix{10},Value{42},live(n){++*live;}
    Data(const Data& d):Prefix{d.padding},Value{d.result},live(d.live){++*live;}
    ~Data(){--*live;}
};
int main(){
    if(std::current_exception())return 1;
    int live=0;
    std::exception_ptr hold;
    try{throw Data(&live);}
    catch(const Value& v){
        if(v.result!=42)return 2;
        hold=std::current_exception();
        if(!hold||hold!=std::current_exception())return 3;
        try{throw 17;}catch(int x){
            if(x!=17||hold==std::current_exception())return 4;
            auto current=std::current_exception();
            try{std::rethrow_exception(hold);}
            catch(const Data& d){if(d.result!=42||d.padding!=10||hold!=std::current_exception())return 5;}
            if(std::current_exception()!=current)return 6;
        }
        if(hold!=std::current_exception())return 7;
    }
    if(live!=1||std::current_exception())return 8;
    auto b=hold;
    auto other=std::move(b);
    hold=nullptr;
    if(live!=1||!other)return 9;
    try{
        try{std::rethrow_exception(other);}
        catch(const Value& x){if(x.result!=42||other!=std::current_exception())return 10;throw;}
    }catch(const Data& d){if(d.padding!=10)return 11;}
    other=nullptr;
    if(live||std::current_exception())return 12;
    auto pi=std::make_exception_ptr(42);
    try{std::rethrow_exception(pi);}catch(int i){return i;}
    return 13;
}
