// SPDX-License-Identifier: Apache-2.0
#include "support/source_timestamp.h"
#include <cx/native_output.hpp>
using cxc::support::SourceStamp;
using cxc::support::format_source_timestamp;
static bool same(const SourceStamp& stamp,const char* date,const char* time) {
    for(unsigned i=0;i<sizeof(stamp.date);++i)if(stamp.date[i]!=date[i])return false;
    for(unsigned i=0;i<sizeof(stamp.time);++i)if(stamp.time[i]!=time[i])return false;
    return true;
}
struct Case {long long second;const char* date;const char* time;};
static const Case cases[]={
    {-1LL,"Dec 31 1969","23:59:59"},
    {0LL,"Jan  1 1970","00:00:00"},
    {-2203891201LL,"Feb 28 1900","23:59:59"},
    {-2203891200LL,"Mar  1 1900","00:00:00"},
    {951827696LL,"Feb 29 2000","12:34:56"},
    {951868800LL,"Mar  1 2000","00:00:00"},
    {4107542399LL,"Feb 28 2100","23:59:59"},
    {4107542400LL,"Mar  1 2100","00:00:00"},
    {1709251199LL,"Feb 29 2024","23:59:59"},
    {1709251200LL,"Mar  1 2024","00:00:00"},
    {-62135596800LL,"Jan  1 0001","00:00:00"},
    {253402300799LL,"Dec 31 9999","23:59:59"},
    {-62167219200LL,"Jan  1 0000","00:00:00"}
};
int main() {
    SourceStamp stamp{};
    for(const auto& test:cases) {
        if(!format_source_timestamp(test.second,stamp)||!same(stamp,test.date,test.time))return 1;
#ifdef CX_SOURCE_TIMESTAMP_DIRECT
        cx::calendar::fields fields{};long long roundtrip=0;
        if(!cx::calendar::cx_calendar_from_unix(test.second,&fields)||
           !cx::calendar::cx_calendar_to_unix(&fields,&roundtrip)||roundtrip!=test.second)return 2;
#endif
    }
    if(format_source_timestamp(-62167219201LL,stamp)||!same(stamp,"Jan  1 0000","00:00:00"))return 3;
    if(format_source_timestamp(253402300800LL,stamp)||!same(stamp,"Jan  1 0000","00:00:00"))return 4;
    if(format_source_timestamp(-9223372036854775807LL-1,stamp)||format_source_timestamp(9223372036854775807LL,stamp)||
       !same(stamp,"Jan  1 0000","00:00:00"))return 5;
#ifdef CX_SOURCE_TIMESTAMP_DIRECT
    cx::calendar::fields invalid{1900,2,29,0,0,0,0,0};
    long long output=17;
    if(cx::calendar::cx_calendar_to_unix(&invalid,&output)||output!=17)return 6;
    invalid.year=2100;if(cx::calendar::cx_calendar_to_unix(&invalid,&output)||output!=17)return 7;
    unsigned long long mono=0;
    if(!cx::native::read_monotonic_ns(mono))return 8;
#endif
    const auto actual=cxc::support::source_stamp_now();
    auto& stream=cx::native::standard_output();
    stream.write(actual.date,11).character(' ').write(actual.time,8).character('\n').flush();
    return stream.good()?42:9;
}
