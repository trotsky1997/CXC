// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_links.hpp"
namespace std::filesystem {
inline path weakly_canonical(const path& p,error_code& code) {
    code.clear();if(p.empty())return {};
    path prefix=absolute(p,code),suffix;
    if(code)return {};
    for(;;) {
        auto state=status(prefix,code);
        if(exists(state))break;
        if(code && code.value()!=CX_ENOENT && code.value()!=CX_ENOTDIR)return {};
        code.clear();
        auto parent=prefix.parent_path();
        if(parent==prefix) {cx::detail::fs::error(code,CX_ENOENT);return {};}
        auto item=prefix.filename();
        if(!item.empty())suffix=item/suffix;
        prefix=std::move(parent);
    }
    auto resolved=canonical(prefix,code);if(code)return {};
    return (suffix.empty()?resolved:resolved/suffix).lexically_normal();
}
inline path weakly_canonical(const path& p) {
    error_code code;auto out=weakly_canonical(p,code);
    if(code)cx::detail::fs::raise("weakly_canonical",p,code);return out;
}
inline path relative(const path& p,const path& base,error_code& code) {
    auto first=weakly_canonical(p,code);if(code)return {};
    auto second=weakly_canonical(base,code);if(code)return {};
    return first.lexically_relative(second);
}
inline path relative(const path& p,error_code& code) {
    auto base=current_path(code);return code?path():relative(p,base,code);
}
inline path relative(const path& p,const path& base) {
    error_code code;auto out=relative(p,base,code);if(code)cx::detail::fs::raise("relative",p,base,code);return out;
}
inline path relative(const path& p) {return relative(p,current_path());}
inline path proximate(const path& p,const path& base,error_code& code) {
    auto out=relative(p,base,code);return code?path():out.empty()?p:out;
}
inline path proximate(const path& p,error_code& code) {
    auto base=current_path(code);return code?path():proximate(p,base,code);
}
inline path proximate(const path& p,const path& base) {
    error_code code;auto out=proximate(p,base,code);if(code)cx::detail::fs::raise("proximate",p,base,code);return out;
}
inline path proximate(const path& p) {return proximate(p,current_path());}
}
