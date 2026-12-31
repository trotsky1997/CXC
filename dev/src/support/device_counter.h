// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <string>
#include <cstring>
#include <limits>

namespace cxc::support {
static inline bool device_counter(const std::string& line,const char* field,unsigned long long& value)
{
    auto at=line.find(field);
    if(at==std::string::npos)return false;
    at+=std::strlen(field);
    const auto start=at;
    value=0;
    while(at<line.size()&&line[at]>='0'&&line[at]<='9')
    {
        const unsigned digit=unsigned(line[at++]-'0');
        if(value>(std::numeric_limits<unsigned long long>::max()-digit)/10)return false;
        value=value*10+digit;
    }
    return at!=start&&(at==line.size()||line[at]==' '||line[at]=='\r');
}
} // namespace cxc::support
