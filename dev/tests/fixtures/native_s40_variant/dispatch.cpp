// SPDX-License-Identifier: Apache-2.0
#include <variant>
#include <string>
#include <vector>
#include <span>

struct Stats {int active=0,made=0,dead=0; bool fail=false;};
struct Record {
    Stats* stats;
    int data;
    Record(Stats& s,int n) noexcept:stats(&s),data(n){++s.active;++s.made;}
    Record(const Record& r):stats(r.stats),data(r.data){
        if(stats->fail)throw 17;
        ++stats->active;++stats->made;
    }
    Record(Record&& r) noexcept:stats(r.stats),data(r.data){
        ++stats->active;++stats->made;r.data=0;
    }
    Record& operator=(const Record& r){
        if(stats->fail)throw 18;
        data=r.data;
        return *this;
    }
    Record& operator=(Record&& r) noexcept { data=r.data;r.data=0;return *this; }
    ~Record() noexcept {--stats->active;++stats->dead;}
};
struct Large {unsigned long values[12];};
struct MoveOnly {
    int value;
    MoveOnly(int n):value(n){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& other) noexcept : value(other.value) {other.value=0;}
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly& operator=(MoveOnly&& other) noexcept {value=other.value;other.value=0;return *this;}
};
using Plain=std::variant<unsigned,int,double>;
using Unique=std::variant<MoveOnly,int>;
using Value=std::variant<int,std::string,Record,std::monostate>;
static_assert(__is_trivially_copyable(Plain));
static_assert(!__is_trivially_copyable(Value));
static_assert(!__is_constructible(Unique,const Unique&));
static_assert(__is_nothrow_constructible(Unique,Unique&&));
static_assert(std::variant_size_v<Value> == 4);
static_assert(__is_same(std::variant_alternative_t<2,const Value>,const Record));
int observe(std::span<const Record> records) {
    return records.size()==1 && records[0].stats->active==1 ? records[0].data : 0;
}
std::vector<Record> coordinates(Stats& stats) {
    std::vector<Record> values;
    values.emplace_back(stats,42);
    return values;
}
int main() {
    Plain a=37u,b=1.5;
    a=b;
    if(a.index()!=2||std::get<double>(a)!=1.5||std::get_if<int>(&b))return 1;
    auto observed=std::visit([](auto& x)->int{++x;return static_cast<int>(x);},a);
    if(observed!=2||std::get<double>(a)!=2.5||std::get<double>(b)!=1.5)return 2;
    const Plain* nil=nullptr;
    if(std::get_if<double>(nil)||!std::holds_alternative<double>(a))return 3;
    try {std::get<int>(b);return 4;} catch(const std::bad_variant_access& e){if(!e.what())return 5;}
    Unique src=MoveOnly(24);
    Unique dst=std::move(src);
    if(std::get<MoveOnly>(dst).value!=24||std::get<MoveOnly>(src).value)return 6;
    Stats s;
    {
        Value direct(std::in_place_type<Record>,s,39);
        if(s.made!=1||s.active!=1||std::get<Record>(direct).data!=39)return 25;
        s.fail=true;
        try {Value fail(std::in_place_type<Record>,std::get<Record>(direct));return 26;}
        catch(int n) {if(n!=17||s.active!=1||s.made!=1)return 27;}
        s.fail=false;
        Value text(std::in_place_type<std::string>,"a\0b",3);
        if(std::get<std::string>(text).size()!=3||std::get<std::string>(text)[2]!='b')return 28;
        Value zero(std::in_place_type<int>);
        if(std::get<int>(zero)!=0)return 29;
    }
    if (observe(coordinates(s))!=42) return 23;
    if (s.active!=0 || s.made!=s.dead) return 24;
    {
        Value x=Record(s,19);
        Value y=std::string("a long independent owned string payload");
        if (x.index()!=2||s.active!=1||std::get<Record>(x).data!=19)return 7;
        s.fail=true;
        try{ y=x;return 8; }catch(int n){if(n!=17)return 9;}
        if(std::get<std::string>(y)!="a long independent owned string payload"||s.active!=1)return 10;
        s.fail=false;
        y=x;
        if(s.active!=2||y.index()!=2||std::get<Record>(y).data!=19)return 11;
        s.fail=true;
        try{ y=x;return 12; }catch(int n){if(n!=18)return 13;}
        if(y.valueless_by_exception()||s.active!=2)return 14;
        s.fail=false;
        y=std::monostate{};
        if(s.active!=1||!std::holds_alternative<std::monostate>(y))return 15;
        y=std::move(x);
        if(s.active!=2||std::get<Record>(x).data||std::get<Record>(y).data!=19)return 16;
        std::vector<Value> values;
        values.push_back(std::move(y));
        values.push_back(9);
        std::span<const Value> borrowed=values;
        if(borrowed.size()!=2||borrowed.data()!=values.data()||std::get<int>(borrowed.last(1)[0])!=9)return 17;
        if(std::get<Record>(borrowed.first(1)[0]).data!=19)return 18;
        std::vector<int> ints{8,9};
        std::span<int> mut=ints;
        mut[0]=1;
        if(ints[0]!=1||mut.last(0).data()!=ints.data()+2)return 19;
        Large large{};
        std::span<const Large> one(&large,1);
        if(one.size_bytes()!=sizeof(Large))return 20;
        std::span<const Large> rejected;
        if(one.try_from(&large,static_cast<std::size_t>(-1),rejected)||!rejected.empty())return 21;
    }
    return s.active==0&&s.made==s.dead?42:22;
}
