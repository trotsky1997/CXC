#include "support/checked_input_range_end.h"
int main() {
    if(cxc::interpretation::checked_input_range_end(0ul,0ul,0ul)!=0ul)return 1;
    if(cxc::interpretation::checked_input_range_end(1ul,1ul,0ul)!=1ul)return 2;
    if(cxc::interpretation::checked_input_range_end(8ul,3ul,5ul)!=8ul)return 3;
    if(cxc::interpretation::checked_input_range_end(8ul,3ul,2ul)!=5ul)return 4;
    if(cxc::interpretation::checked_input_range_end(8ul,0ul,1ul)!=0ul)return 5;
    if(cxc::interpretation::checked_input_range_end(8ul,9ul,0ul)!=0ul)return 6;
    if(cxc::interpretation::checked_input_range_end(8ul,3ul,6ul)!=0ul)return 7;
    if(cxc::interpretation::checked_input_range_end(18446744073709551615ul,1ul,18446744073709551614ul)!=18446744073709551615ul)return 8;
    if(cxc::interpretation::checked_input_range_end(18446744073709551615ul,18446744073709551615ul,0ul)!=18446744073709551615ul)return 9;
    if(cxc::interpretation::checked_input_range_end(18446744073709551615ul,1ul,18446744073709551615ul)!=0ul)return 10;
    if(cxc::interpretation::checked_input_range_end(9223372036854775808ul,9223372036854775807ul,1ul)!=9223372036854775808ul)return 11;
    if(cxc::interpretation::checked_input_range_end(8ul,2ul,18446744073709551615ul)!=0ul)return 12;
    return 42;
}
