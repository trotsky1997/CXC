// SPDX-License-Identifier: Apache-2.0
#include "support/memory/arena.h"
static int made=0;
static int throw_at=-1;
struct Token {
    int data;
    Token():data(++made) {if(made==throw_at)throw 71;}
    Token(const Token&)=delete;
    Token& operator=(const Token&)=delete;
};
struct Pod {uint32_t a,b;};
static_assert(std::is_trivially_destructible<Token>::value);
static_assert(!std::is_trivially_copyable<Token>::value);
static_assert(std::is_trivially_copyable<Pod>::value);
int main()
{
    Arena arena;
    const auto beginning=arena.mark();
    if(arena.bytes_reserved()!=0)return 1;
    Token* first=arena.allocate_array<Token>(0);
    if(made!=1||first->data!=1)return 2;
    const auto reserved=arena.bytes_reserved();
    if(reserved!=16384)return 3;
    auto* ints=arena.allocate_array<uint64_t>(3);
    if((reinterpret_cast<uintptr_t>(ints)&7)!=0)return 4;
    ints[0]=12;ints[1]=34;ints[2]=56;
    const Pod original[2]={{7,9},{11,13}};
    Pod* copy=arena.copy_array(original,2);
    if(copy==original||copy[0].a!=7||copy[1].b!=13)return 5;
    if(!arena.copy_array<Pod>(nullptr,0))return 6;
    const char text[3]={'x','\0','z'};
    const char* stored=arena.copy_string(text,3);
    if(stored[0]!='x'||stored[1]!='\0'||stored[2]!='z'||stored[3]!='\0')return 7;
    if(arena.copy_string(nullptr,0)[0]!='\0')return 8;
    const auto checkpoint=arena.mark();
    auto* large=static_cast<unsigned char*>(arena.allocate(20000,64));
    if((reinterpret_cast<uintptr_t>(large)&63)!=0||arena.bytes_reserved()<=reserved)return 9;
    large[0]=0x12;large[19999]=0xab;
    if(large[0]!=0x12||large[19999]!=0xab||ints[2]!=56)return 10;
    arena.rewind(checkpoint);
    if(arena.bytes_reserved()!=reserved||stored[2]!='z'||copy[0].b!=9)return 11;
    auto* a=arena.allocate(32,16);
    arena.rewind(checkpoint);
    auto* b=arena.allocate(32,16);
    if(a!=b)return 12;
    const auto current=arena.mark();
    try {arena.allocate(8,0);return 13;}catch(const std::bad_alloc&){}
    try {arena.allocate(8,3);return 14;}catch(const std::bad_alloc&){}
    try {arena.allocate(static_cast<std::size_t>(-1),16);return 15;}catch(const std::bad_alloc&){}
    try {arena.allocate(8,static_cast<std::size_t>(1)<<63);return 16;}catch(const std::bad_alloc&){}
    try {arena.allocate_array<uint64_t>(static_cast<std::size_t>(-1));return 17;}
    catch(const std::bad_array_new_length&){}
    try {arena.copy_array<Pod>(nullptr,static_cast<std::size_t>(-1));return 18;}
    catch(const std::bad_array_new_length&){}
    try {arena.copy_string(nullptr,static_cast<std::size_t>(-1));return 19;}
    catch(const std::bad_array_new_length&){}
    auto after=arena.mark();
    if(after.head!=current.head||after.next!=current.next||after.limit!=current.limit||
       arena.bytes_reserved()!=reserved)return 20;
    const int before_made=made;
    throw_at=before_made+2;
    try {arena.allocate_array<Token>(5000);return 21;}catch(int why){if(why!=71)return 22;}
    after=arena.mark();
    if(made!=before_made+2||after.head!=current.head||after.next!=current.next||
       after.limit!=current.limit||arena.bytes_reserved()!=reserved||first->data!=1)return 23;
    throw_at=-1;
    Token* recovered=arena.allocate_array<Token>(3);
    if(recovered[2].data!=before_made+5||made!=before_made+5||ints[0]!=12)return 24;
    arena.rewind(beginning);
    if(arena.bytes_reserved()!=0)return 25;
    return 42;
}
