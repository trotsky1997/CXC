#include <cx/checked_allocation_extent.hpp>
int main() {
    if(cx::rt::checked_allocation_extent(1ul,24ul)!=25ul)return 1;
    if(cx::rt::checked_allocation_extent(0ul,0ul)!=0ul)return 2;
    if(cx::rt::checked_allocation_extent(0ul,24ul)!=24ul)return 3;
    if(cx::rt::checked_allocation_extent(4096ul,63ul)!=4159ul)return 4;
    if(cx::rt::checked_allocation_extent(9223372036854775806ul,1ul)!=9223372036854775807ul)return 5;
    if(cx::rt::checked_allocation_extent(9223372036854775807ul,0ul)!=9223372036854775807ul)return 6;
    if(cx::rt::checked_allocation_extent(1ul,9223372036854775806ul)!=9223372036854775807ul)return 7;
    if(cx::rt::checked_allocation_extent(9223372036854775807ul,1ul)!=0ul)return 8;
    if(cx::rt::checked_allocation_extent(9223372036854775808ul,0ul)!=0ul)return 9;
    if(cx::rt::checked_allocation_extent(0ul,9223372036854775808ul)!=0ul)return 10;
    if(cx::rt::checked_allocation_extent(18446744073709551615ul,1ul)!=0ul)return 11;
    if(cx::rt::checked_allocation_extent(1ul,18446744073709551615ul)!=0ul)return 12;
    return 42;
}
