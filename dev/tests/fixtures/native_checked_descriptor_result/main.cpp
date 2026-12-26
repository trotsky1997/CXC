#include <cx/checked_descriptor_result.hpp>
int main() {
    if(cxc_native_descriptor::checked_descriptor_result(0l)!=0)return 1;
    if(cxc_native_descriptor::checked_descriptor_result(3l)!=3)return 2;
    if(cxc_native_descriptor::checked_descriptor_result(42l)!=42)return 3;
    if(cxc_native_descriptor::checked_descriptor_result(-4l)!=-4)return 4;
    if(cxc_native_descriptor::checked_descriptor_result(-22l)!=-22)return 5;
    if(cxc_native_descriptor::checked_descriptor_result(-4095l)!=-4095)return 6;
    if(cxc_native_descriptor::checked_descriptor_result(2147483647l)!=2147483647)return 7;
    if(cxc_native_descriptor::checked_descriptor_result(-2147483648l)!=(-2147483647-1))return 8;
    if(cxc_native_descriptor::checked_descriptor_result(2147483648l)!=-75)return 9;
    if(cxc_native_descriptor::checked_descriptor_result(-2147483649l)!=-75)return 10;
    if(cxc_native_descriptor::checked_descriptor_result(9223372036854775807l)!=-75)return 11;
    return 42;
}
