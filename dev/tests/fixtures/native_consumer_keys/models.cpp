// SPDX-License-Identifier: Apache-2.0
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

struct Guard {
    int* count;
    explicit Guard(int& n) : count(&n) { ++*count; }
    Guard(const Guard&)=delete;
    Guard& operator=(const Guard&) noexcept(false) { return *this; }
    ~Guard() { --*count; }
};
struct Sample {
    double value;
    explicit Sample(double x) : value(x) {}
};
struct Link {
    std::string name;
    bool flag=false;
    auto operator<=>(const Link&) const=default;
};
struct Payload {
    int value;
    explicit Payload(int n) : value(n) {}
    Payload(const Payload&)=delete;
    Payload(Payload&& other) noexcept : value(other.value) { other.value=0; }
};
int main() {
    int count=0;
    {
        std::optional<Guard> guard;
        guard.emplace(count);
        if (count!=1) return 1;
    }
    if (count) return 2;
    std::optional<std::tuple<std::string,std::string,int>> key;
    key.emplace("a","b",3);
    auto moved=std::move(key);
    if (!moved || std::get<1>(*moved)!="b" || std::get<2>(*moved)!=3) return 3;
    const double data[3]={1.25,-7.5,8};
    std::vector<Sample> samples(data,data+3);
    if (samples[0].value!=1.25 || samples[1].value!=-7.5 || samples[2].value!=8) return 4;
    std::vector<int> a{3,9}, b{3,10}, c{3,10,0};
    if (!(a<b && b>a && b<c) || c<b || a>a) return 5;
    Link first{std::string("a\0B",3),false}, second{std::string("a\0C",3),false}, third{second.name,true};
    if (!(first<second && second<third) || third<first) return 6;
    using Log=std::variant<std::monostate,bool,long,unsigned long,double,std::string>;
    if (!(Log{}==Log{}) || Log{1L}==Log{1UL} || Log{true}==Log{1L}) return 7;
    Log text=std::string("a\0b",3);
    if (!(text==Log{std::string("a\0b",3)}) || text==Log{std::string("a")}) return 8;
    Payload requests[2]={Payload(1),Payload(42)};
    auto borrowed=std::span<Payload>(requests,2);
    Payload received(std::move(borrowed[1]));
    if (requests[1].value || requests[0].value!=1) return 9;
    return received.value;
}
