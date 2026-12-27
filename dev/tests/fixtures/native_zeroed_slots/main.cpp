// SPDX-License-Identifier: Apache-2.0
#include "support/memory/zeroed_slots.h"
#include "support/byte_output.h"
#include <cstdint>
#include <utility>

using cxc::support::ZeroedSlots;
using cxc::support::zeroed_slot_field;
namespace output=cxc::support::byte_output;
struct Key {
    std::uint64_t key;
    std::uint32_t entry;
    static bool zeroed_representation() noexcept {
        const Key z{};return zeroed_slot_field(z.key)&&zeroed_slot_field(z.entry);
    }
};
struct Type {
    std::uint32_t hash;
    const int* type;
    static bool zeroed_representation() noexcept {
        const Type z{};return zeroed_slot_field(z.hash)&&zeroed_slot_field(z.type);
    }
};
struct Overload {
    const int* scope;
    const int* name;
    const int* signature;
    int* node;
    static bool zeroed_representation() noexcept {
        const Overload z{};return zeroed_slot_field(z.scope)&&zeroed_slot_field(z.name)&&zeroed_slot_field(z.signature)&&zeroed_slot_field(z.node);
    }
};
enum class Filter:std::uint8_t{ordinary,other};
struct Result {int* binding;int* functions;bool ambiguous,injected,shared,redeclared;std::uint32_t base;};
struct Member {
    const int* scope;
    const int* name;
    Filter filter;
    std::uint32_t epoch;
    Result result;
    static bool zeroed_representation() noexcept {
        const Member z{};return zeroed_slot_field(z.scope)&&zeroed_slot_field(z.name)&&zeroed_slot_field(z.filter)&&
            zeroed_slot_field(z.epoch)&&zeroed_slot_field(z.result.binding)&&zeroed_slot_field(z.result.functions)&&
            zeroed_slot_field(z.result.ambiguous)&&zeroed_slot_field(z.result.injected)&&zeroed_slot_field(z.result.shared)&&
            zeroed_slot_field(z.result.redeclared)&&zeroed_slot_field(z.result.base);
    }
};
struct Nonzero {
    std::uint64_t key;
    static bool zeroed_representation() noexcept {
        const Nonzero z{1};return zeroed_slot_field(z.key);
    }
};
static_assert(sizeof(Key)==16&&sizeof(Type)==16&&sizeof(Overload)==32&&sizeof(Member)==48);
template<class T>
bool record_owner(const ZeroedSlots<T>& slots) {
    auto& sink=output::stdout_sink();
    return output::write_report(sink,"owner ",static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(slots.begin())),
        ' ',static_cast<unsigned long long>(slots.size()*sizeof(T)),'\n')&&output::flush(sink);
}
int main() {
    if(!Key::zeroed_representation()||!Type::zeroed_representation()||!Overload::zeroed_representation()||!Member::zeroed_representation())return 1;
    ZeroedSlots<Key> keys(1024);
    if(!record_owner(keys))return 20;
    for(const auto& k:keys)if(k.key||k.entry)return 2;
    keys[0]={12,7};keys[1023]={99,11};
    auto* old_data=keys.begin();
    ZeroedSlots<Key> old(keys.doubled_size());
    if(!record_owner(old))return 20;
    old.swap(keys);
    if(old.begin()!=old_data||old.size()!=1024||keys.size()!=2048||keys.begin()==old_data)return 3;
    for(const auto& k:keys)if(k.key||k.entry)return 4;
    keys[12]=old[0];keys[99]=old[1023];
    ZeroedSlots<Key> moved(std::move(old));
    if(old.begin()!=old.end()||old.size()!=0||moved.begin()!=old_data||moved[1023].entry!=11)return 5;
    ZeroedSlots<Key> replacement(512);
    if(!record_owner(replacement))return 20;
    replacement=std::move(moved);
    if(moved.size()!=0||replacement.begin()!=old_data||replacement[0].entry!=7)return 6;
    auto* live=replacement.begin();replacement=std::move(replacement);
    if(replacement.begin()!=live||replacement.size()!=1024)return 7;
    ZeroedSlots<Key> empty(0);
    if(empty.size()!=0||empty.begin()!=empty.end()||empty.doubled_size()!=0)return 8;
    empty.swap(keys);
    if(keys.size()!=0||keys.begin()!=keys.end()||empty[12].key!=12||empty[99].entry!=11)return 9;
    int entity=41;
    ZeroedSlots<Type> types(256);
    if(!record_owner(types))return 20;
    for(const auto& t:types)if(t.hash||t.type)return 10;
    types[11]={7,&entity};
    ZeroedSlots<Overload> overloads(256);
    if(!record_owner(overloads))return 20;
    for(const auto& o:overloads)if(o.scope||o.name||o.signature||o.node)return 11;
    overloads[4]={&entity,&entity,&entity,&entity};
    ZeroedSlots<Member> members(256);
    if(!record_owner(members))return 20;
    for(const auto& m:members)
        if(m.scope||m.name||m.filter!=Filter::ordinary||m.epoch||m.result.binding||m.result.functions||
           m.result.ambiguous||m.result.injected||m.result.shared||m.result.redeclared||m.result.base)return 12;
    members[8]={&entity,&entity,Filter::other,2,{&entity,&entity,true,true,false,true,17}};
    if(types[11].type!=&entity||overloads[4].node!=&entity||members[8].result.base!=17)return 13;
    unsigned refusals=0;
    try {ZeroedSlots<Key> too_large(static_cast<std::size_t>(-1)/sizeof(Key)+1);}catch(const std::bad_alloc&){++refusals;}
    try {ZeroedSlots<Nonzero> no(1);}catch(const std::logic_error&){++refusals;}
    try {(void)keys[0];}catch(const std::out_of_range&){++refusals;}
    const auto& view=empty;
    try {(void)view[view.size()];}catch(const std::out_of_range&){++refusals;}
    if(refusals!=4||empty[12].entry!=7||replacement[1023].key!=99)return 14;
    return 42;
}
