// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace driver {
inline bool begins(const std::string& value,const char* prefix)
{
    return value.compare(0,std::strlen(prefix),prefix)==0;
}

// Exact existing driver argument predicate; an explicit sysroot option
// prevents automatically selecting the distribution's relocated sysroot.
inline bool has_foreign_sysroot(const std::vector<std::string>& rest)
{
    return std::any_of(rest.begin(),rest.end(),[](const std::string& arg) {
        return arg=="--sysroot" || begins(arg,"--sysroot=") || begins(arg,"-isysroot");
    });
}
}
