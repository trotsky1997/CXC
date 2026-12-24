// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_native.hpp"
struct cx_fs_timestamp {long long seconds;unsigned nanoseconds;};
extern "C" int cx_fs_modified_time(const cx_fs_char*,__SIZE_TYPE__,bool,cx_fs_timestamp*) noexcept;
extern "C" int cx_fs_set_modified_time(const cx_fs_char*,__SIZE_TYPE__,bool,const cx_fs_timestamp*) noexcept;
#ifndef CX_FS_TIMESTAMP_NATIVE_ONLY
#define CX_FS_HAS_FILE_TIME_TYPE 1
#include "filesystem.hpp"
#include <chrono>
#include <limits>
namespace cx::filesystem {
inline constexpr bool has_conforming_file_time_type=true;
struct file_timestamp {
    long long seconds=0;unsigned nanoseconds=0;
    constexpr bool is_valid()const noexcept{return nanoseconds<1000000000;}
    friend bool operator==(const file_timestamp&,const file_timestamp&)=default;
    friend bool operator<(file_timestamp a,file_timestamp b)noexcept{
        return a.seconds<b.seconds||(a.seconds==b.seconds&&a.nanoseconds<b.nanoseconds);
    }
    friend bool operator>(file_timestamp a,file_timestamp b)noexcept{return b<a;}
    friend bool operator<=(file_timestamp a,file_timestamp b)noexcept{return !(b<a);}
    friend bool operator>=(file_timestamp a,file_timestamp b)noexcept{return !(a<b);}
};
constexpr cx_fs_timestamp to_native(file_timestamp t)noexcept{return {t.seconds,t.nanoseconds};}
constexpr file_timestamp from_native(cx_fs_timestamp t)noexcept{return {t.seconds,t.nanoseconds};}
constexpr file_timestamp modified_timestamp(const cx_fs_info& t)noexcept{return {t.modified_seconds,t.modified_nanoseconds};}
inline int read_modified_timestamp(const cx_fs_char* p,__SIZE_TYPE__ size,file_timestamp& out,bool follow=true)noexcept {
    cx_fs_timestamp value{};auto error=cx_fs_modified_time(p,size,follow,&value);
    if(!error)out=from_native(value);return error;
}
inline int write_modified_timestamp(const cx_fs_char* p,__SIZE_TYPE__ size,file_timestamp value,bool follow=true)noexcept {
    auto native=to_native(value);return cx_fs_set_modified_time(p,size,follow,&native);
}
inline file_timestamp last_write_timestamp(const std::filesystem::path& p,std::error_code& code)noexcept {
    file_timestamp out;cx::detail::fs::error(code,read_modified_timestamp(p.c_str(),p.native().size(),out));return out;
}
inline file_timestamp last_write_timestamp(const std::filesystem::path& p) {
    std::error_code code;auto out=last_write_timestamp(p,code);if(code)cx::detail::fs::raise("last_write_timestamp",p,code);return out;
}
inline void last_write_timestamp(const std::filesystem::path& p,file_timestamp value,std::error_code& code)noexcept {
    cx::detail::fs::error(code,write_modified_timestamp(p.c_str(),p.native().size(),value));
}
inline void last_write_timestamp(const std::filesystem::path& p,file_timestamp value) {
    std::error_code code;last_write_timestamp(p,value,code);if(code)cx::detail::fs::raise("last_write_timestamp",p,code);
}
}
namespace std::filesystem {
using file_time_type=chrono::file_clock::time_point;
namespace __cx_time {
using duration=chrono::file_clock::duration;
using rep=duration::rep;
static_assert(duration::period::num==1&&duration::period::den==1000000000,
    "this SDK file clock uses nanosecond ticks");
inline __int128 epoch()noexcept {
    return chrono::file_clock::from_sys(chrono::sys_time<chrono::nanoseconds>{}).time_since_epoch().count();
}
}
inline file_time_type last_write_time(const path& p,error_code& code)noexcept {
    cx_fs_timestamp native{};auto error=cx_fs_modified_time(p.c_str(),p.native().size(),true,&native);
    if(error){cx::detail::fs::error(code,error);return file_time_type::min();}
    const __int128 count=__cx_time::epoch()+__int128(native.seconds)*1000000000+native.nanoseconds;
    if(count<numeric_limits<__cx_time::rep>::min()||count>numeric_limits<__cx_time::rep>::max()) {
        cx::detail::fs::error(code,CX_EOVERFLOW);return file_time_type::min();
    }
    code.clear();return file_time_type(__cx_time::duration(static_cast<__cx_time::rep>(count)));
}
inline file_time_type last_write_time(const path& p) {
    error_code code;auto out=last_write_time(p,code);if(code)cx::detail::fs::raise("last_write_time",p,code);return out;
}
inline void last_write_time(const path& p,file_time_type value,error_code& code)noexcept {
    __int128 count=__int128(value.time_since_epoch().count())-__cx_time::epoch();
    auto seconds=count/1000000000;auto fraction=count%1000000000;
    if(fraction<0){--seconds;fraction+=1000000000;}
    if(seconds<__int128(-__LONG_LONG_MAX__)-1||seconds>__LONG_LONG_MAX__) {cx::detail::fs::error(code,CX_EOVERFLOW);return;}
    cx_fs_timestamp native{static_cast<long long>(seconds),static_cast<unsigned>(fraction)};
    cx::detail::fs::error(code,cx_fs_set_modified_time(p.c_str(),p.native().size(),true,&native));
}
inline void last_write_time(const path& p,file_time_type value) {
    error_code code;last_write_time(p,value,code);if(code)cx::detail::fs::raise("last_write_time",p,code);
}
}
#endif
