// SPDX-License-Identifier: Apache-2.0
#include "support/peak_rss.h"
#include "../../../../sdk/runtime/peak_rss_value.hpp"
#include <cstdlib>
#include <cx/native_output.hpp>
struct Pages {
    unsigned char* data;
    ~Pages(){std::free(data);}
};
int main() {
    unsigned long long check=17;
    if(cxc_native_resource::checked_peak_rss_kib(-1,check)||check!=17)return 1;
    if(!cxc_native_resource::checked_peak_rss_kib(0,check)||check!=0)return 2;
    if(!cxc_native_resource::checked_peak_rss_kib(0x7fffffffffffffffL,check)||check!=0x7fffffffffffffffULL)return 3;
    const auto before=cxc::support::peak_rss_kib();
    unsigned long long during=0;
    {
        constexpr unsigned bytes=8*1024*1024;
        Pages pages{static_cast<unsigned char*>(std::malloc(bytes))};
        if(!pages.data)return 4;
        volatile unsigned char* touched=pages.data;
        unsigned count=0;
        for(unsigned i=0;i<bytes;i+=4096) {touched[i]=static_cast<unsigned char>(count);++count;}
        if(count!=2048||touched[bytes-4096]!=255)return 5;
        during=cxc::support::peak_rss_kib();
    }
    const auto after=cxc::support::peak_rss_kib();
    if(during<before||after<during)return 6;
    auto& output=cx::native::standard_output();
    output.text("rss ").unsigned_decimal(before).character(' ').unsigned_decimal(during)
          .character(' ').unsigned_decimal(after).character('\n').flush();
    return output.good()?42:7;
}
