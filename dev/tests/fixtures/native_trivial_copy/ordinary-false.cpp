// SPDX-License-Identifier: Apache-2.0
#include <cx/trivial_copy_patterns.hpp>
enum class Tag:unsigned char{None,One};
struct Record{Tag tag;unsigned long index;};
struct Limits{unsigned long a,b,c,d;};
static_assert(cx::rt::is_trivially_copyable<const Record&>::value);
int main(){return 42;}
