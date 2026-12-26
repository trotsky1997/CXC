// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "../../../sdk/runtime/calendar_math.hpp"
#include <stdexcept>
#if __STDC_HOSTED__
#include <chrono>
#else
#include <cx/native_platform_linux.hpp>
#endif
namespace cxc::support {
// The compiler's predefined translation date/time, from one real UTC
// timestamp. Fixed format and ownership, never a borrowed libc tm buffer.
struct SourceStamp {char date[12];char time[9];};
inline bool format_source_timestamp(long long seconds,SourceStamp& out) noexcept {
    cx::calendar::fields fields{};
    if(!cxc_native_calendar::from_unix(seconds,&fields)||fields.year<0||fields.year>9999)return false;
    constexpr char months[]="JanFebMarAprMayJunJulAugSepOctNovDec";
    SourceStamp next{};
    const unsigned index=static_cast<unsigned>(fields.month-1)*3;
    next.date[0]=months[index];next.date[1]=months[index+1];next.date[2]=months[index+2];
    next.date[3]=' ';
    next.date[4]=fields.day<10?' ':static_cast<char>('0'+fields.day/10);
    next.date[5]=static_cast<char>('0'+fields.day%10);next.date[6]=' ';
    next.date[7]=static_cast<char>('0'+fields.year/1000);
    next.date[8]=static_cast<char>('0'+fields.year/100%10);
    next.date[9]=static_cast<char>('0'+fields.year/10%10);
    next.date[10]=static_cast<char>('0'+fields.year%10);
    next.time[0]=static_cast<char>('0'+fields.hour/10);next.time[1]=static_cast<char>('0'+fields.hour%10);
    next.time[2]=':';
    next.time[3]=static_cast<char>('0'+fields.minute/10);next.time[4]=static_cast<char>('0'+fields.minute%10);
    next.time[5]=':';
    next.time[6]=static_cast<char>('0'+fields.second/10);next.time[7]=static_cast<char>('0'+fields.second%10);
    out=next;
    return true;
}
inline SourceStamp source_stamp_now() {
#if __STDC_HOSTED__
    const long long seconds=std::chrono::floor<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
#else
    long long seconds=0;
    if(!cx::native::read_realtime_seconds(seconds))throw std::runtime_error("translation UTC clock read failed");
#endif
    SourceStamp stamp{};
    if(!format_source_timestamp(seconds,stamp))throw std::runtime_error("translation UTC timestamp outside four-digit-year range");
    return stamp;
}
}
