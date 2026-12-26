#include "support/checked_u32_limit.h"
int main() {
    if(checked_u32_limit(0ul)!=0u)return 1;
    if(checked_u32_limit(42ul)!=42u)return 2;
    if(checked_u32_limit(4294967295ul)!=4294967295u)return 3;
    if(checked_u32_limit(4294967296ul)!=0u)return 4;
    if(checked_u32_limit(18446744073709551615ul)!=0u)return 5;
    return 42;
}
