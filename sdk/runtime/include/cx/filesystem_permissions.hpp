// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_native.hpp"
extern "C" int cx_fs_permissions(const cx_fs_char*,__SIZE_TYPE__,unsigned,unsigned) noexcept;
#ifndef CX_FS_PERMISSIONS_NATIVE_ONLY
#include "filesystem.hpp"

namespace std::filesystem {
enum class perm_options : unsigned {
    replace=1, add=2, remove=4, nofollow=8
};
constexpr perm_options operator|(perm_options a,perm_options b) noexcept {
    return static_cast<perm_options>(unsigned(a)|unsigned(b));
}
constexpr perm_options operator&(perm_options a,perm_options b) noexcept {
    return static_cast<perm_options>(unsigned(a)&unsigned(b));
}
constexpr perm_options operator^(perm_options a,perm_options b) noexcept {
    return static_cast<perm_options>(unsigned(a)^unsigned(b));
}
constexpr perm_options operator~(perm_options a) noexcept {
    return static_cast<perm_options>(~unsigned(a));
}
constexpr perm_options& operator|=(perm_options& a,perm_options b) noexcept{return a=a|b;}
constexpr perm_options& operator&=(perm_options& a,perm_options b) noexcept{return a=a&b;}
constexpr perm_options& operator^=(perm_options& a,perm_options b) noexcept{return a=a^b;}

// Exactly one of replace, add, or remove is required. nofollow applies to
// the final path component. Errors leave the supplied error_code set.
inline void permissions(const path& p,perms mode,perm_options options,error_code& code) noexcept {
    cx::detail::fs::error(code,cx_fs_permissions(p.c_str(),p.native().size(),unsigned(mode),unsigned(options)));
}
inline void permissions(const path& p,perms mode,perm_options options=perm_options::replace) {
    error_code code;permissions(p,mode,options,code);if(code)cx::detail::fs::raise("permissions",p,code);
}
inline void permissions(const path& p,perms mode,error_code& code) noexcept {
    permissions(p,mode,perm_options::replace,code);
}
}

#endif
