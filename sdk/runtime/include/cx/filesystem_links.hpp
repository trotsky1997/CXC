// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_native.hpp"
extern "C" int cx_fs_canonical(const cx_fs_char*,__SIZE_TYPE__,cx_fs_char**,__SIZE_TYPE__*) noexcept;
extern "C" int cx_fs_read_symlink(const cx_fs_char*,__SIZE_TYPE__,cx_fs_char**,__SIZE_TYPE__*) noexcept;
extern "C" int cx_fs_create_link(const cx_fs_char*,__SIZE_TYPE__,const cx_fs_char*,__SIZE_TYPE__,unsigned) noexcept;
#ifndef CX_FS_LINKS_NATIVE_ONLY
#include "filesystem.hpp"
namespace std::filesystem {
inline path canonical(const path& p,error_code& code) {
    cx::detail::fs::returned_path out;
    cx::detail::fs::error(code,cx_fs_canonical(p.c_str(),p.native().size(),&out.data,&out.size));
    return code?path():out.take();
}
inline path canonical(const path& p) {
    error_code code;auto out=canonical(p,code);
    if(code)cx::detail::fs::raise("canonical",p,code);return out;
}
inline path read_symlink(const path& p,error_code& code) {
    cx::detail::fs::returned_path out;
    cx::detail::fs::error(code,cx_fs_read_symlink(p.c_str(),p.native().size(),&out.data,&out.size));
    return code?path():out.take();
}
inline path read_symlink(const path& p) {
    error_code code;auto out=read_symlink(p,code);
    if(code)cx::detail::fs::raise("read_symlink",p,code);return out;
}
inline void create_symlink(const path& target,const path& link,error_code& code)noexcept {
    cx::detail::fs::error(code,cx_fs_create_link(target.c_str(),target.native().size(),link.c_str(),link.native().size(),0));
}
inline void create_directory_symlink(const path& target,const path& link,error_code& code)noexcept {
    cx::detail::fs::error(code,cx_fs_create_link(target.c_str(),target.native().size(),link.c_str(),link.native().size(),1));
}
inline void create_hard_link(const path& target,const path& link,error_code& code)noexcept {
    cx::detail::fs::error(code,cx_fs_create_link(target.c_str(),target.native().size(),link.c_str(),link.native().size(),2));
}
inline void create_symlink(const path& target,const path& link) {
    error_code code;create_symlink(target,link,code);if(code)cx::detail::fs::raise("create_symlink",target,link,code);
}
inline void create_directory_symlink(const path& target,const path& link) {
    error_code code;create_directory_symlink(target,link,code);if(code)cx::detail::fs::raise("create_directory_symlink",target,link,code);
}
inline void create_hard_link(const path& target,const path& link) {
    error_code code;create_hard_link(target,link,code);if(code)cx::detail::fs::raise("create_hard_link",target,link,code);
}
}
#endif
