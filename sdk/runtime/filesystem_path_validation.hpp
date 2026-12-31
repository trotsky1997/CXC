// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "include/cx/filesystem_path_native.hpp"
#include "include/cx/errno.hpp"
namespace cx::native::filesystem_detail {
static constexpr __SIZE_TYPE__ path_limit=1048576;
static inline int validate_counted_path(const cx_fs_char* text,__SIZE_TYPE__ size) noexcept {
    if(!text)return CX_EINVAL;
#if defined(CX_NATIVE_SELECTED_FS_PATHS)
    if(size>path_limit)return CX_ENAMETOOLONG;
#endif
    for(__SIZE_TYPE__ i=0;i<size;++i)if(text[i]==0)return CX_EINVAL;
    return text[size]==0?0:CX_EINVAL;
}
}
