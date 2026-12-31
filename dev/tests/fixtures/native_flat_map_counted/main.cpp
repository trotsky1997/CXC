// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/flat_map.h"
#include <cx/native_output.hpp>
// Same actual FlatMap uint64_t->uint32_t shape as ELF section lookup.
struct CollidingHash {
    uint64_t operator()(uint64_t) const noexcept {return 1;}
};
static int default_calls=0,fail_at=0;
struct DefaultProbe {
    uint64_t value;
    DefaultProbe(){++default_calls;if(default_calls==fail_at)throw std::length_error("slot construction");}
};
struct ProbeHash {
    uint64_t operator()(const DefaultProbe& x) const noexcept {return x.value;}
};
bool operator==(const DefaultProbe& a,const DefaultProbe& b) noexcept{return a.value==b.value;}
static_assert(std::is_trivially_copyable<DefaultProbe>::value);
static_assert(std::is_trivially_destructible<DefaultProbe>::value);
using Map=FlatMap<uint64_t,uint32_t,CollidingHash,true>;
int main(int argc,char**) {
    if(argc>1){cxc::support::CountedArray<int> slots(2);return slots[2];}
    Map m;
    if(m.size()||m.capacity()||m.find(0))return 1;
    for(uint64_t k=0;k<32;++k)m.insert(k,static_cast<uint32_t>(k+100));
    if(m.capacity()!=64||m.size()!=32||m.work().growths!=1)return 2;
    // The value is genuinely borrowed from an old slot, and must be
    // copied before growth invalidates the borrow.
    const uint32_t* old=m.find(7);if(!old||*old!=107)return 3;
    m.insert(32,*old);
    for(uint64_t k=33;k<40;++k)m.insert(k,static_cast<uint32_t>(k+100));
    if(m.size()!=40||m.capacity()!=128||!m.find(32)||*m.find(32)!=107)return 4;
    for(uint64_t k=0;k<32;++k)if(!m.find(k)||*m.find(k)!=k+100)return 5;
    if(m.find(99)||m.work().growths!=2||m.work().rehashed!=32||m.work().inserted!=40)return 6;
    try {m.insert(7,42);return 7;}catch(const std::logic_error&) {}
    if(m.size()!=40||*m.find(7)!=107)return 8;
    const auto work=m.work();
    Map moved(std::move(m));
    if(m.size()||m.capacity()||moved.size()!=40||*moved.find(32)!=107)return 9;
    moved.clear(0);
    if(moved.size()||moved.capacity()||moved.find(7))return 10;
    moved.insert(55,42);
    if(moved.capacity()!=64||*moved.find(55)!=42)return 11;
    moved.clear();
    if(moved.size()||moved.capacity()!=64||moved.find(55))return 12;
    // Exact finite growth refusal leaves all current values present.
    Map limited(64);
    for(uint64_t k=0;k<32;++k)limited.insert(k,static_cast<uint32_t>(k));
    try {limited.insert(32,42);return 13;}catch(const std::length_error&) {}
    if(limited.size()!=32||limited.capacity()!=64||limited.find(32)||*limited.find(31)!=31)return 14;
    // Actual new[] typed default construction failure after a genuine
    // allocated block must release that block and preserve existing map.
    FlatMap<DefaultProbe,uint32_t,ProbeHash,true> pending;
    DefaultProbe key;
    for(uint64_t k=0;k<32;++k){key.value=k;pending.insert(key,static_cast<uint32_t>(k+7));}
    const int before=default_calls;
    fail_at=before+3;key.value=32;
    try {pending.insert(key,42);return 15;}catch(const std::length_error&) {}
    fail_at=0;
    if(default_calls!=before+3||pending.size()!=32||pending.capacity()!=64||pending.find(key))return 16;
    key.value=31;if(!pending.find(key)||*pending.find(key)!=38)return 17;
    key.value=32;pending.insert(key,42);
    if(pending.size()!=33||pending.capacity()!=128||*pending.find(key)!=42||
       pending.work().growths!=2||pending.work().rehashed!=32)return 18;
    auto& out=cx::native::standard_output();
    out.text("map ").unsigned_decimal(work.probes).character(' ')
       .unsigned_decimal(work.growths).character(' ').unsigned_decimal(work.rehashed)
       .character(' ').unsigned_decimal(work.inserted)
       .text("\nrollback ").unsigned_decimal(pending.work().growths).character(' ')
       .unsigned_decimal(pending.work().rehashed).character(' ')
       .unsigned_decimal(pending.work().inserted).character('\n').flush();
    return out.good()?42:19;
}
