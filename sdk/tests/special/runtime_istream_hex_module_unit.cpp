// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    std::istringstream input("0x1.8p2!");double value=0;input>>std::hexfloat>>value;
    runtime_unit::expect(!input.fail()&&value==6&&input.get()=='!');
    return runtime_unit::finish();
}
