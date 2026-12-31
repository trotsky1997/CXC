// SPDX-License-Identifier: Apache-2.0
#include <optional>
#include <string>
#include <stdexcept>
#include <utility>
static int live=0,copies=0,destroyed=0;
static bool fail=false;
struct Probe {
    int value;
    explicit Probe(int v) noexcept:value(v){++live;}
    Probe(const Probe& other):value(other.value) {
        ++copies;if(fail)throw std::length_error("copy");++live;
    }
    Probe(Probe&& other) noexcept:value(other.value){other.value=-1;++live;}
    Probe& operator=(const Probe& other) {
        ++copies;if(fail)throw std::length_error("assign");value=other.value;return *this;
    }
    Probe& operator=(Probe&& other) noexcept {value=other.value;other.value=-1;return *this;}
    ~Probe() noexcept {--live;++destroyed;}
};
std::optional<std::string> make_owner(bool good) {
    if(!good)return std::nullopt;
    std::string value("A\0B",3);
    return value;
}
int main(int argc,char**) {
    if(argc>1){std::optional<int> empty;return *empty;}
    std::optional<int> scalar;
    const std::optional<int> number(42);
    if(scalar||!number.has_value()||*number!=42)return 1;
    scalar=number;if(!scalar||*scalar!=42)return 2;
    scalar=std::nullopt;scalar.reset();if(scalar)return 3;
    auto empty=make_owner(false);
    auto owner=make_owner(true);
    if(empty||!owner||owner->size()!=3||(*owner)[1]!=0||(*owner)[2]!='B')return 4;
    auto copied=owner;
    if(!copied||copied->data()==owner->data()||*copied!=*owner)return 5;
    auto moved=std::move(owner);
    if(!moved||!owner||moved->size()!=3||!owner->empty())return 6;
    auto* old=moved->data();
    empty=std::move(moved);
    if(!empty||!moved||empty->data()!=old||!moved->empty())return 7;
    empty.reset();if(empty)return 8;
    empty=copied;if(!empty||*empty!=*copied||empty->data()==copied->data())return 9;
    auto* value_address=&*empty;
    empty=copied;if(&*empty!=value_address||*empty!=*copied)return 10;
    copied=std::nullopt;if(copied)return 11;
    const auto& observed=empty;
    if(!observed||observed->size()!=3||(*observed)[0]!='A')return 12;
    {
        Probe source(42);
        std::optional<Probe> original(source);
        std::optional<Probe> target;
        if(live!=2||copies!=1||original->value!=42)return 13;
        fail=true;
        try {target=original;return 14;}catch(const std::length_error&) {}
        if(target||!original||original->value!=42||live!=2||copies!=2)return 15;
        fail=false;target=original;
        if(!target||target->value!=42||live!=3||copies!=3)return 16;
        target->value=17;
        fail=true;
        try {target=original;return 17;}catch(const std::length_error&) {}
        if(!target||target->value!=17||live!=3||copies!=4)return 18;
        fail=false;target.reset();target.reset();if(live!=2||target)return 19;
        target=std::move(original);
        if(!target||!original||target->value!=42||original->value!=-1||live!=3)return 20;
    }
    if(live!=0||destroyed!=4)return 21;
    if(scalar.value_or(short(27))!=27||number.value_or(11)!=42)return 22;
    if(&number.value()!=&*number||std::move(number).value()!=42)return 23;
    try { scalar.value();return 24; }
    catch(const std::bad_optional_access& e) {if(!e.what()||!e.what()[0])return 25;}
    try { std::move(scalar).value();return 26; }
    catch(const std::exception&) {}
    scalar.emplace(33);
    scalar.value()=42;
    if(std::move(scalar).value()!=42||!scalar)return 27;
    {
        Probe fallback(13);
        std::optional<Probe> original;
        if(original.value_or(fallback).value!=13||fallback.value!=13)return 28;
        original.emplace(42);
        if(original.value_or(std::move(fallback)).value!=42||fallback.value!=13)return 29;
        Probe got=std::move(original).value_or(std::move(fallback));
        if(got.value!=42||fallback.value!=13||!original||original->value!=-1)return 30;
        original.reset();
        Probe other=std::move(original).value_or(std::move(fallback));
        if(other.value!=13||fallback.value!=-1||original)return 31;
    }
    if(live!=0)return 32;
    const std::optional<int> none,small(12);
    if(none<none||number<number||none>small||small>number||number<=small||none>=number)return 33;
    if(!(none<=none)||!(small>=none)||!(number>small)||!(small<number)||!(none<number))return 34;
    return 42;
}
