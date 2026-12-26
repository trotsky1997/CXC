// SPDX-License-Identifier: Apache-2.0
#include "native_descriptor_codes.hpp"
int main() {
    if(cxc_native_descriptor::interrupted()!=-4)return 1;
    if(cxc_native_descriptor::invalid()!=-22)return 2;
    if(cxc_native_descriptor::interrupted()>=0)return 3;
    if(cxc_native_descriptor::invalid()>=cxc_native_descriptor::interrupted())return 4;
    return 42;
}
