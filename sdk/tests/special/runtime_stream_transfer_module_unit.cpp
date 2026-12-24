// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    std::istringstream source("data|tail");std::stringbuf before;source.get(before,'|');
    runtime_unit::expect(before.str()=="data"&&source.gcount()==4&&source.get()=='|');
    std::ostringstream output;output<<source.rdbuf();runtime_unit::expect(output.str()=="tail"&&!output.fail());
    return runtime_unit::finish();
}
