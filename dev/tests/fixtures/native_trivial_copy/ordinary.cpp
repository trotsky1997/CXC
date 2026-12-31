// SPDX-License-Identifier: Apache-2.0
#include <cx/trivial_copy_patterns.hpp>
enum class Tag:unsigned char{None,One};
struct Record{Tag tag;unsigned long index;};
struct Limits{unsigned long a,b,c,d;};
struct NontrivialDtor{~NontrivialDtor(){}};
struct NontrivialCopy{NontrivialCopy(const NontrivialCopy&) {}};
static_assert(cx::rt::is_trivially_copyable<int>::value);
static_assert(cx::rt::is_trivially_copyable<const volatile int>::value);
static_assert(cx::rt::is_trivially_copyable<bool>::value);
static_assert(cx::rt::is_trivially_copyable<unsigned char>::value);
static_assert(cx::rt::is_trivially_copyable<unsigned long>::value);
static_assert(cx::rt::is_trivially_copyable<Record>::value);
static_assert(cx::rt::is_trivially_copyable<const Record>::value);
static_assert(cx::rt::is_trivially_copyable<Limits>::value);
static_assert(!cx::rt::is_trivially_copyable<int&>::value);
static_assert(!cx::rt::is_trivially_copyable<const Record&>::value);
static_assert(!cx::rt::is_trivially_copyable<Limits&&>::value);
static_assert(!cx::rt::is_trivially_copyable<void>::value);
static_assert(!cx::rt::is_trivially_copyable<NontrivialDtor>::value);
static_assert(!cx::rt::is_trivially_copyable<NontrivialCopy>::value);
int main(){return 42;}
