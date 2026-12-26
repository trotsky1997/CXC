// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/bounded_hash_owner.h"
#include <string>
#include <cx/native_output.hpp>

using cxc::support::BoundedHashOwner;
using cxc::support::HashUnit;
struct ConstantHash {
    std::size_t operator()(const std::string&) const noexcept {return 7;}
};
// Failure witness only: actual throwing construction, not a claimed
// production mapped type or emulated allocator failure.
static int starts=0,live=0;
static bool fail=false;
struct ThrowValue {
    ThrowValue(){++starts;if(fail)throw std::length_error("test constructor");++live;}
    ~ThrowValue() noexcept {--live;}
};

int main() {
    BoundedHashOwner<std::string,HashUnit> names(6);
    const std::string existing(".Lcppgm.0"), next(".Lcppgm.1");
    auto first=names.get_or_insert(existing);
    if(!first.inserted||!first.value||names.size()!=1||names.capacity()!=4)return 1;
    if(names.get_or_insert(existing).inserted||names.work().node_allocations!=1)return 2;
    names.reserve(6);
    if(names.capacity()!=8||names.find(existing)!=first.value||names.work().rehash_nodes!=1)return 3;
    if(!names.get_or_insert(next).inserted)return 4;
    const char a_bytes[2]={'A',static_cast<char>(144)};
    const char b_bytes[2]={'B',static_cast<char>(13)};
    const std::string a(a_bytes,2),b(b_bytes,2);
    if(std::hash<std::string>{}(a)!=std::hash<std::string>{}(b)||a==b)return 5;
    auto a_node=names.get_or_insert(a);
    auto b_node=names.get_or_insert(b);
    if(!a_node.inserted||!b_node.inserted||a_node.value==b_node.value)return 6;
    const char nul_bytes[3]={'x',0,'y'};
    const std::string nul(nul_bytes,3),shortened("x");
    if(!names.get_or_insert(nul).inserted||!names.get_or_insert(shortened).inserted)return 7;
    if(names.size()!=6||names.find(existing)!=first.value||names.find(nul)==names.find(shortened))return 8;
    const std::string absent("absent");
    try {names.get_or_insert(absent);return 9;} catch(const std::length_error&) {}
    try {names.reserve(7);return 10;} catch(const std::length_error&) {}
    if(names.size()!=6||names.capacity()!=8||names.find(absent)||names.find(existing)!=first.value)return 11;
    auto old_work=names.work();
    if(old_work.insertions!=6||old_work.node_allocations!=6||old_work.duplicates!=1||
       old_work.bucket_allocations!=2||old_work.bucket_releases!=1||old_work.rehashes!=2)return 12;
    BoundedHashOwner<std::string,HashUnit> moved(std::move(names));
    if(names.size()!=0||names.bucket_count()!=0||moved.find(existing)!=first.value)return 13;
    moved.clear();
    if(moved.size()!=0||moved.work().node_releases!=6||moved.find(existing))return 14;
    BoundedHashOwner<std::string,HashUnit,ConstantHash> clustered(5);
    const std::string s0("0"),s1("1"),s2("2"),s3("3"),s4("4");
    auto stable=clustered.get_or_insert(s0).value;
    clustered.get_or_insert(s1);clustered.get_or_insert(s2);clustered.get_or_insert(s3);
    clustered.get_or_insert(s4);
    if(clustered.size()!=5||clustered.bucket_count()!=16||clustered.find(s0)!=stable||
       clustered.get_or_insert(s4).inserted||clustered.find(absent))return 15;
    const auto collision_work=clustered.work();
    if(collision_work.rehash_nodes!=4||collision_work.node_allocations!=5||
       collision_work.duplicates!=1||collision_work.probes<20)return 16;
    BoundedHashOwner<std::string,ThrowValue> rollback(4);
    auto initial=rollback.get_or_insert(s0).value;
    fail=true;
    try {rollback.get_or_insert(s1);return 17;} catch(const std::length_error&) {}
    fail=false;
    if(rollback.size()!=1||rollback.capacity()!=4||rollback.find(s0)!=initial||
       rollback.find(s1)||starts!=2||live!=1||rollback.work().node_allocations!=2||
       rollback.work().node_releases!=1)return 18;
    rollback.clear();
    if(live!=0||rollback.work().node_releases!=2)return 19;
    auto& out=cx::native::standard_output();
    out.text("set ").unsigned_decimal(old_work.probes).character(' ').unsigned_decimal(old_work.rehash_nodes)
       .character(' ').unsigned_decimal(old_work.insertions).character(' ').unsigned_decimal(old_work.duplicates)
       .text("\ncluster ").unsigned_decimal(collision_work.probes).character(' ')
       .unsigned_decimal(collision_work.rehash_nodes).character(' ').unsigned_decimal(collision_work.insertions)
       .character(' ').unsigned_decimal(collision_work.duplicates).text("\nrollback ")
       .unsigned_decimal(rollback.work().node_allocations).character(' ').unsigned_decimal(rollback.work().node_releases)
       .character('\n').flush();
    return out.good()?42:20;
}
