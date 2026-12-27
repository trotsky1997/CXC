// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_copy_lifetime_effect.hpp"
using namespace cxc::gpu_compile;
static bool equal(const LowirMemoryInitializationCopy& a,const LowirMemoryInitializationCopy& b) {
    return a.instruction==b.instruction&&a.location.file==b.location.file&&
           a.location.line==b.location.line&&a.location.column==b.location.column&&
           a.location.scope==b.location.scope&&a.slot==b.slot&&a.byte_offset==b.byte_offset&&
           a.bytes==b.bytes&&a.zero_init==b.zero_init&&a.source_known==b.source_known&&
           a.complete_slot==b.complete_slot&&a.partial_write==b.partial_write&&a.source_file==b.source_file;
}
int main(){
    LowirCopyLifetimeEffect absent;
    if(absent.initialization_present||!absent.initialization.source_file.empty())return 1;
    LowirCopyLifetimeEffect absent_copy=absent;
    LowirCopyLifetimeEffect absent_move=static_cast<LowirCopyLifetimeEffect&&>(absent_copy);
    if(absent_copy.initialization_present||absent_move.initialization_present)return 2;
    LowirMemoryInitializationCopy row;
    row.instruction=7;row.location={1,12,3,4};row.slot=6;row.byte_offset=~std::uint64_t{0}-8;
    row.bytes=8;row.zero_init=false;row.source_known=true;row.complete_slot=false;row.partial_write=true;
    row.source_file="actual-path/0123456789abcdefghijklmnopqrstuvwxyz/0123456789abcdefghijklmnopqrstuvwxyz/record.cx";
    const auto original_file=row.source_file;
    absent.publish_initialization(row);
    if(!absent.initialization_present||!equal(absent.initialization,row)||
       absent.initialization.source_file.data()==row.source_file.data())return 3;
    row.source_file[0]='X';
    if(absent.initialization.source_file!=original_file)return 4;
    LowirCopyLifetimeEffect copy=absent;
    if(!copy.initialization_present||!equal(copy.initialization,absent.initialization)||
       copy.initialization.source_file.data()==absent.initialization.source_file.data())return 5;
    LowirCopyLifetimeEffect moved=static_cast<LowirCopyLifetimeEffect&&>(copy);
    if(!copy.initialization_present||!moved.initialization_present||
       !equal(moved.initialization,absent.initialization))return 6;
    LowirCopyLifetimeEffect assigned;assigned=absent;
    if(!assigned.initialization_present||!equal(assigned.initialization,absent.initialization)||
       assigned.initialization.source_file.data()==absent.initialization.source_file.data())return 7;
    LowirCopyLifetimeEffect move_assigned;move_assigned=static_cast<LowirCopyLifetimeEffect&&>(assigned);
    if(!move_assigned.initialization_present||!equal(move_assigned.initialization,absent.initialization))return 8;
    row.instruction=9;row.source_file="second-owned-path/abcdefghijklmnopqrstuvwxyz/0123456789/abcdefghijklmnopqrstuvwxyz.cx";
    absent.publish_initialization(row);
    if(!absent.initialization_present||!equal(absent.initialization,row)||
       moved.initialization.source_file!=original_file||move_assigned.initialization.source_file!=original_file)return 9;
    return 42;
}
