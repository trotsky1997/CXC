#include "support/stack_distance.h"
int main() {
    if (stack_bytes_used(77ul,35ul)!=42ul) return 1;
    if (stack_bytes_used(35ul,77ul)!=42ul) return 2;
    if (stack_bytes_used(18446744073709551615ul,0ul)!=18446744073709551615ul) return 3;
    if (stack_bytes_used(0ul,18446744073709551615ul)!=18446744073709551615ul) return 4;
    if (stack_bytes_used(18446744073709551615ul,18446744073709551615ul)!=0ul) return 5;
    return 42;
}
