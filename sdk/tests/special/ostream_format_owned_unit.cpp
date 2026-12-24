// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <iomanip>
#include <string_view>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main(){
    std::ostringstream integers;
    integers<<std::hex<<std::showbase<<std::uppercase<<42<<' '<<std::dec<<std::showpos<<-12<<' '<<12;
    expect(integers.str()=="0X2A -12 +12");
    std::ostringstream internal;internal<<std::internal<<std::setfill('0')<<std::setw(6)<<-42;
    expect(internal.str()=="-00042"&&internal.width()==0);
    std::ostringstream padding;padding<<std::left<<std::setfill('.')<<std::setw(4)<<std::string("x")<<7;
    expect(padding.str()=="x...7");
    std::ostringstream boolean;boolean<<std::boolalpha<<true<<' '<<false<<' '<<std::noboolalpha<<true;
    expect(boolean.str()=="true false 1");
    std::ostringstream fixed;fixed<<std::fixed<<std::setprecision(2)<<1.25<<' '<<-0.0;
    expect(fixed.str()=="1.25 -0.00");
    std::ostringstream scientific;scientific<<std::scientific<<std::setprecision(1)<<1.0;
    expect(scientific.str()=="1.0e+00");
    std::ostringstream general;general<<std::setprecision(3)<<std::showpoint<<12.0;
    expect(general.str()=="12.0");
    std::ostringstream hex;hex<<std::hexfloat<<1.5;expect(hex.str()=="0x1.8p+0");
    std::ostringstream embedded;embedded<<std::string_view("a\0b",3)<<std::ends;
    expect(embedded.str().size()==4&&embedded.str()[1]=='\0'&&embedded.str()[3]=='\0');
    std::wostringstream wide;wide<<L"wide "<<42<<L' '<<std::fixed<<std::setprecision(1)<<2.5;
    expect(wide.str()==L"wide 42 2.5");
    std::ostringstream lines;lines<<"line"<<std::endl;expect(lines.str()=="line\n");
    return runtime_unit::finish();
}
