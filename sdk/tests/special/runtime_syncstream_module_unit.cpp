// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main(){
    std::ostringstream destination;
    {
        std::osyncstream message(destination);message<<"value "<<42<<std::endl;
        runtime_unit::expect(destination.str().empty());
        message<<std::flush_emit;
        runtime_unit::expect(destination.str()=="value 42\n");
        message<<"tail";
    }
    runtime_unit::expect(destination.str()=="value 42\ntail");
    std::wostringstream wide;{std::wosyncstream message(wide);message<<L"wide";}
    runtime_unit::expect(wide.str()==L"wide");
    return runtime_unit::finish();
}
