// SPDX-License-Identifier: Apache-2.0
#include "support/cppgm_counted_io.h"

namespace {
using cxc::support::PhaseDurationText;
using cxc::support::phase_duration_text;
namespace output=cxc::support::byte_output;
struct Case { double value; const char* expected; };
const Case cases[]={
    {0.0,"0"},{-0.0,"-0"},{1.25,"1.25"},{0.0001,"0.0001"},
    {0.00001,"1e-05"},{0.000001,"1e-06"},
    {123456.5,"123456"},{123455.5,"123456"},
    {999998.5,"999998"},{999999.5,"1e+06"},
    {999999.0,"999999"},{1000000.0,"1e+06"},
    {0x1p-1074,"4.94066e-324"},{0x1.fffffffffffffp1023,"1.79769e+308"},
};
bool equal(const PhaseDurationText& text,const char* expected) {
    std::size_t n=0;while(expected[n])++n;
    if(n!=text.size)return false;
    for(std::size_t i=0;i<n;++i)if(expected[i]!=text.bytes[i])return false;
    return true;
}
}
int main(int argc,char**) {
    auto& sink=output::stdout_sink();
    if(argc>1)return output::not_implemented_batch(stdin,sink)?42:2;
    for(const auto& c:cases) {
        PhaseDurationText text{};
        if(!phase_duration_text(c.value,text)||!equal(text,c.expected))return 3;
        if(!output::write_report_line(sink,output::PhaseMilliseconds{c.value}))return 4;
    }
    PhaseDurationText untouched{};untouched.bytes[0]='!';untouched.size=1;
    const auto infinity=__builtin_bit_cast(double,0x7ff0000000000000ULL);
    const auto nan=__builtin_bit_cast(double,0x7ff8000000000001ULL);
    if(phase_duration_text(-1.0,untouched)||phase_duration_text(infinity,untouched)||phase_duration_text(nan,untouched))return 5;
    if(untouched.size!=1||untouched.bytes[0]!='!')return 6;
    return 42;
}
