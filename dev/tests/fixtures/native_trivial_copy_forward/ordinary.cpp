// SPDX-License-Identifier: Apache-2.0
#include <cx/trivial_copy_patterns.hpp>
enum class Tag:unsigned char{None,One};
struct Record{Tag tag;unsigned long index;};
struct Limits{unsigned long a,b,c,d;};
struct NontrivialDtor{~NontrivialDtor(){}};
struct NontrivialCopy{NontrivialCopy(const NontrivialCopy&) {}};
static_assert(cx::rt::is_trivially_copyable_v<int>);
static_assert(cx::rt::is_trivially_copyable_v<Record>);
static_assert(cx::rt::is_trivially_copyable_v<const Record>);
static_assert(cx::rt::is_trivially_copyable_v<Limits>);
static_assert(!cx::rt::is_trivially_copyable_v<int&>);
static_assert(!cx::rt::is_trivially_copyable_v<const Record&>);
static_assert(!cx::rt::is_trivially_copyable_v<Limits&&>);
static_assert(!cx::rt::is_trivially_copyable_v<void>);
static_assert(cx::rt::is_trivially_copyable_v<const volatile int>);
static_assert(cx::rt::is_trivially_copyable_v<bool>);
static_assert(cx::rt::is_trivially_copyable_v<unsigned char>);
static_assert(cx::rt::is_trivially_copyable_v<unsigned long>);
static_assert(!cx::rt::is_trivially_copyable_v<NontrivialDtor>);
static_assert(!cx::rt::is_trivially_copyable_v<NontrivialCopy>);
int main(){
bool b0=cx::rt::is_trivially_copyable_v<int>;
bool b1=cx::rt::is_trivially_copyable_v<Record>;
bool b2=cx::rt::is_trivially_copyable_v<const Record>;
bool b3=cx::rt::is_trivially_copyable_v<Limits>;
bool b4=cx::rt::is_trivially_copyable_v<int&>;
bool b5=cx::rt::is_trivially_copyable_v<const Record&>;
bool b6=cx::rt::is_trivially_copyable_v<Limits&&>;
bool b7=cx::rt::is_trivially_copyable_v<void>;
if(!b0)return 1;
if(!b1)return 1;
if(!b2)return 1;
if(!b3)return 1;
if(b4)return 1;
if(b5)return 1;
if(b6)return 1;
if(b7)return 1;
return 42;}
