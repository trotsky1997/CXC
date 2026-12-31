// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_filesystem_path.hpp>
#include <cx/filesystem_path_native.hpp>
#include <system_error>
// Private exact strong path-error owner; not the public memory closure.
#include <cx/native_shared_ptr.hpp>
#include <cstdint>
#include <chrono>
#include <cstdlib>
#include <cx/native_linux_io.hpp>

namespace std::filesystem {
// Actual metadata values from selected POSIX status.
enum class file_type:signed char {none=0,not_found=-1,regular=1,directory=2,symlink=3,block=4,character=5,fifo=6,socket=7,unknown=8};
enum class perms:unsigned {
    none=0,owner_read=0400,owner_write=0200,owner_exec=0100,owner_all=0700,
    group_read=0040,group_write=0020,group_exec=0010,group_all=0070,
    others_read=0004,others_write=0002,others_exec=0001,others_all=0007,
    all=0777,set_uid=04000,set_gid=02000,sticky_bit=01000,mask=07777,unknown=0xffff
};
constexpr perms operator&(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)&unsigned(b));}
constexpr perms operator|(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)|unsigned(b));}
constexpr perms operator^(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)^unsigned(b));}
constexpr perms operator~(perms a)noexcept{return static_cast<perms>(~unsigned(a));}
constexpr perms& operator|=(perms& a,perms b)noexcept{return a=a|b;}
constexpr perms& operator&=(perms& a,perms b)noexcept{return a=a&b;}
constexpr perms& operator^=(perms& a,perms b)noexcept{return a=a^b;}
class file_status {
    file_type type_=file_type::none;
    perms permissions_=perms::unknown;
public:
    file_status()noexcept=default;
    explicit file_status(file_type type,perms permissions=perms::unknown)noexcept:type_(type),permissions_(permissions){}
    file_type type()const noexcept{return type_;}
    perms permissions()const noexcept{return permissions_;}
    void type(file_type value)noexcept{type_=value;}
    void permissions(perms value)noexcept{permissions_=value;}
    friend bool operator==(const file_status&,const file_status&)=default;
};
class filesystem_error : public system_error {
    struct paths {
        filesystem::path first,second;
        paths(const filesystem::path& a,const filesystem::path& b):first(a),second(b){}
    };
    shared_ptr<paths> paths_;
    static const filesystem::path& empty_path()noexcept{static const filesystem::path empty;return empty;}
public:
    filesystem_error(const std::string& text,error_code code):system_error(code,text){}
    filesystem_error(const std::string& text,const filesystem::path& first,error_code code)
        :system_error(code,text),paths_(make_shared<paths>(first,filesystem::path())){}
    filesystem_error(const std::string& text,const filesystem::path& first,const filesystem::path& second,error_code code)
        :system_error(code,text),paths_(make_shared<paths>(first,second)){}
    filesystem_error(const filesystem_error&)noexcept=default;
    filesystem_error& operator=(const filesystem_error&)noexcept=default;
    const filesystem::path& path1()const noexcept{return paths_?paths_->first:empty_path();}
    const filesystem::path& path2()const noexcept{return paths_?paths_->second:empty_path();}
    const char* what()const noexcept override{return system_error::what();}
};
inline bool status_known(file_status s)noexcept{return s.type()!=file_type::none;}
inline bool exists(file_status s)noexcept{return status_known(s)&&s.type()!=file_type::not_found;}
inline bool is_regular_file(file_status s)noexcept{return s.type()==file_type::regular;}
inline bool is_directory(file_status s)noexcept{return s.type()==file_type::directory;}
inline bool is_symlink(file_status s)noexcept{return s.type()==file_type::symlink;}
inline bool is_block_file(file_status s)noexcept{return s.type()==file_type::block;}
inline bool is_character_file(file_status s)noexcept{return s.type()==file_type::character;}
inline bool is_fifo(file_status s)noexcept{return s.type()==file_type::fifo;}
inline bool is_socket(file_status s)noexcept{return s.type()==file_type::socket;}
inline bool is_other(file_status s)noexcept{return exists(s)&&!is_regular_file(s)&&!is_directory(s)&&!is_symlink(s);}
}
namespace cx::rt::native_fs_detail {
inline void error(std::error_code& code,int value)noexcept{
    if(value)code.assign(value,std::system_category());else code.clear();
}
[[noreturn]] inline void raise(const char* operation,const std::filesystem::path& p,std::error_code code){
    std::string text;if(!native_char_string_access::try_copy_c_string(text,operation))throw std::bad_alloc{};
    throw std::filesystem::filesystem_error(text,p,code);
}
[[noreturn]] inline void raise(const char* operation,const std::filesystem::path& first,
                              const std::filesystem::path& second,std::error_code code){
    std::string text;if(!native_char_string_access::try_copy_c_string(text,operation))throw std::bad_alloc{};
    throw std::filesystem::filesystem_error(text,first,second,code);
}
inline std::filesystem::file_status status(const std::filesystem::path& path,bool follow,std::error_code& code)noexcept {
    cx_fs_info info{};const int result=cx_fs_status(path.c_str(),path.native().size(),follow,&info);
    error(code,result);
    if(result==CX_ENOENT||result==CX_ENOTDIR)return std::filesystem::file_status(std::filesystem::file_type::not_found);
    if(result)return {};
    return std::filesystem::file_status(static_cast<std::filesystem::file_type>(info.type),static_cast<std::filesystem::perms>(info.permissions));
}
struct returned_path {
    char* data=nullptr;
    std::size_t size=0;
    ~returned_path(){cx_fs_free(data);}
    std::filesystem::path take()const{return std::filesystem::path(std::string_view(data,size));}
};
}
namespace std::filesystem {
inline file_status status(const path& p,error_code& ec)noexcept{return cx::rt::native_fs_detail::status(p,true,ec);}
inline file_status symlink_status(const path& p,error_code& ec)noexcept{return cx::rt::native_fs_detail::status(p,false,ec);}
inline file_status status(const path& p){error_code ec;auto s=status(p,ec);if(s.type()==file_type::none)cx::rt::native_fs_detail::raise("status",p,ec);return s;}
inline file_status symlink_status(const path& p){error_code ec;auto s=symlink_status(p,ec);if(s.type()==file_type::none)cx::rt::native_fs_detail::raise("symlink_status",p,ec);return s;}
inline bool exists(const path& p,error_code& ec)noexcept{auto s=status(p,ec);if(status_known(s))ec.clear();return exists(s);}
inline bool exists(const path& p){return exists(status(p));}
inline bool is_regular_file(const path& p,error_code& ec)noexcept{return is_regular_file(status(p,ec));}
inline bool is_regular_file(const path& p){return is_regular_file(status(p));}
inline bool is_directory(const path& p,error_code& ec)noexcept{return is_directory(status(p,ec));}
inline bool is_directory(const path& p){return is_directory(status(p));}
// The selected runtime owns getenv through the startup environment.
// Preserve relative paths and do not skip a configured but invalid value.
inline path temp_directory_path(error_code& ec) {
    const char* selected=nullptr;
    const char* names[]={"TMPDIR","TMP","TEMP","TEMPDIR"};
    for(const auto* name:names)if((selected=std::getenv(name)))break;
    path result(selected ? selected : "/tmp");
    if(is_directory(result,ec))return result;
    if(!ec)cx::rt::native_fs_detail::error(ec,CX_ENOTDIR);
    return {};
}
inline path temp_directory_path() {
    error_code ec;
    auto result=temp_directory_path(ec);
    if(ec)cx::rt::native_fs_detail::raise("temp_directory_path",{},ec);
    return result;
}
enum class perm_options:unsigned {replace=1,add=2,remove=4,nofollow=8};
constexpr perm_options operator|(perm_options a,perm_options b)noexcept{return static_cast<perm_options>(unsigned(a)|unsigned(b));}
constexpr perm_options operator&(perm_options a,perm_options b)noexcept{return static_cast<perm_options>(unsigned(a)&unsigned(b));}
constexpr perm_options operator^(perm_options a,perm_options b)noexcept{return static_cast<perm_options>(unsigned(a)^unsigned(b));}
constexpr perm_options operator~(perm_options a)noexcept{return static_cast<perm_options>(~unsigned(a));}
constexpr perm_options& operator|=(perm_options& a,perm_options b)noexcept{return a=a|b;}
constexpr perm_options& operator&=(perm_options& a,perm_options b)noexcept{return a=a&b;}
constexpr perm_options& operator^=(perm_options& a,perm_options b)noexcept{return a=a^b;}
inline void permissions(const path& p,perms mode,perm_options options,error_code& ec) noexcept {
    const unsigned op=unsigned(options)&7;
    if((unsigned(options)&~15u) || (op!=1 && op!=2 && op!=4) ||
       p.native().find('\0')!=string::npos){
        cx::rt::native_fs_detail::error(ec,CX_EINVAL);
        return;
    }
    const bool nofollow=(unsigned(options)&8)!=0;
    unsigned bits=unsigned(mode)&07777;
    if(op!=1) {
        const auto before=cx::rt::native_fs_detail::status(p,!nofollow,ec);
        if(ec)return;
        const unsigned current=unsigned(before.permissions());
        bits=op==2 ? current|bits : current&~bits;
    }
    // Do not fall back to following a symlink on kernels lacking fchmodat2.
    const long result=nofollow ? cx_linux_chmod_nofollow(p.c_str(),bits) : cx_linux_chmod(p.c_str(),bits);
    cx::rt::native_fs_detail::error(ec,result<0?cx_errno_from_os(-result):0);
}
inline void permissions(const path& p,perms mode,error_code& ec) noexcept {
    permissions(p,mode,perm_options::replace,ec);
}
inline void permissions(const path& p,perms mode,perm_options options=perm_options::replace) {
    error_code ec;
    permissions(p,mode,options,ec);
    if(ec)cx::rt::native_fs_detail::raise("permissions",p,ec);
}

inline bool is_symlink(const path& p,error_code& ec)noexcept{return is_symlink(symlink_status(p,ec));}
inline bool is_symlink(const path& p){return is_symlink(symlink_status(p));}
inline bool equivalent(const path& first,const path& second,error_code& ec)noexcept{
    cx_fs_info a{},b{};
    const int left=cx_fs_status(first.c_str(),first.native().size(),true,&a);
    // A missing component is not an identity. Still check the second
    // operand for a hard error (loop, permission failure, invalid path).
    if(left&&left!=CX_ENOENT&&left!=CX_ENOTDIR){
        cx::rt::native_fs_detail::error(ec,left);
        return false;
    }
    const int right=cx_fs_status(second.c_str(),second.native().size(),true,&b);
    const int error=right&&right!=CX_ENOTDIR?right:(left||right?CX_ENOENT:0);
    cx::rt::native_fs_detail::error(ec,error);
    return !error&&a.device==b.device&&a.inode==b.inode;
}
inline bool equivalent(const path& first,const path& second){
    error_code ec;
    bool same=equivalent(first,second,ec);
    if(ec)throw filesystem_error("equivalent",first,second,ec);
    return same;
}
inline uintmax_t file_size(const path& p,error_code& ec)noexcept{
    cx_fs_info info{};int result=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    if(!result&&info.type!=CX_FS_REGULAR)result=info.type==CX_FS_DIRECTORY?CX_EISDIR:CX_EINVAL;
    cx::rt::native_fs_detail::error(ec,result);return result?static_cast<uintmax_t>(-1):info.size;
}
inline uintmax_t file_size(const path& p){error_code ec;auto n=file_size(p,ec);if(ec)cx::rt::native_fs_detail::raise("file_size",p,ec);return n;}
inline uintmax_t hard_link_count(const path& p,error_code& ec)noexcept{
    cx_fs_info info{};const int result=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    cx::rt::native_fs_detail::error(ec,result);return result?static_cast<uintmax_t>(-1):info.links;
}
inline uintmax_t hard_link_count(const path& p){error_code ec;auto n=hard_link_count(p,ec);if(ec)cx::rt::native_fs_detail::raise("hard_link_count",p,ec);return n;}
inline path current_path(error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_current_path(&r.data,&r.size));return ec?path():r.take();}
inline path current_path(){error_code ec;auto p=current_path(ec);if(ec)cx::rt::native_fs_detail::raise("current_path",path(),ec);return p;}
inline void current_path(const path& p,error_code& ec)noexcept{cx::rt::native_fs_detail::error(ec,cx_fs_set_current_path(p.c_str(),p.native().size()));}
inline void current_path(const path& p){error_code ec;current_path(p,ec);if(ec)cx::rt::native_fs_detail::raise("current_path",p,ec);}
inline path absolute(const path& p,error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_absolute(p.c_str(),p.native().size(),&r.data,&r.size));return ec?path():r.take();}
inline path absolute(const path& p){error_code ec;auto result=absolute(p,ec);if(ec)cx::rt::native_fs_detail::raise("absolute",p,ec);return result;}
inline path canonical(const path& p,error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_canonical(p.c_str(),p.native().size(),&r.data,&r.size));return ec?path():r.take();}
inline path canonical(const path& p){error_code ec;auto result=canonical(p,ec);if(ec)cx::rt::native_fs_detail::raise("canonical",p,ec);return result;}
inline path weakly_canonical(const path& p,error_code& ec){
    ec.clear();
    path prefix=p;
    while(!prefix.empty()){
        const auto state=status(prefix,ec);
        if(exists(state)){
            // Resolve links and '..' in the existing prefix before normalizing
            // the unresolved suffix. Only separators originally present at
            // the end of that suffix may produce an empty final component.
            path result=canonical(prefix,ec);
            if(ec||prefix.native().size()==p.native().size())return result;
            size_t start=prefix.native().size();
            while(start<p.native().size()&&p.native()[start]=='/')++start;
            result/=path(string_view(p.c_str()+start,p.native().size()-start));
            return result.lexically_normal();
        }
        // ENOENT and ENOTDIR alone map to not_found. A loop, permission
        // error or invalid counted path must not become a lexical success.
        if(state.type()!=file_type::not_found)return {};
        path parent=prefix.parent_path();
        if(parent==prefix)return {};
        prefix=std::move(parent);
        ec.clear();
    }
    // With no existing prefix, a relative path stays relative.
    return p.lexically_normal();
}
inline path weakly_canonical(const path& p){
    error_code ec;
    auto result=weakly_canonical(p,ec);
    if(ec)cx::rt::native_fs_detail::raise("weakly_canonical",p,ec);
    return result;
}
inline path relative(const path& p,const path& base,error_code& ec){
    const auto first=weakly_canonical(p,ec);
    if(ec)return {};
    const auto second=weakly_canonical(base,ec);
    if(ec)return {};
    return first.lexically_relative(second);
}
inline path relative(const path& p,error_code& ec){
    auto base=current_path(ec);
    return ec?path():relative(p,base,ec);
}
inline path relative(const path& p,const path& base){
    error_code ec;
    auto result=relative(p,base,ec);
    if(ec)throw filesystem_error("relative",p,base,ec);
    return result;
}
inline path relative(const path& p){return relative(p,current_path());}
enum class copy_options : unsigned {none=0,skip_existing=1,overwrite_existing=2,update_existing=4,
    recursive=8,copy_symlinks=16,skip_symlinks=32,directories_only=64,create_symlinks=128,create_hard_links=256};
constexpr copy_options operator|(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)|unsigned(b));}
constexpr copy_options operator&(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)&unsigned(b));}
constexpr copy_options operator^(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)^unsigned(b));}
constexpr copy_options operator~(copy_options a)noexcept{return static_cast<copy_options>(~unsigned(a));}
constexpr copy_options& operator|=(copy_options& a,copy_options b)noexcept{return a=a|b;}
constexpr copy_options& operator&=(copy_options& a,copy_options b)noexcept{return a=a&b;}
constexpr copy_options& operator^=(copy_options& a,copy_options b)noexcept{return a=a^b;}

inline bool create_directory(const path& p,error_code& code)noexcept{
    bool created=false;cx::rt::native_fs_detail::error(code,cx_fs_create_directory(p.c_str(),p.native().size(),&created));return created;
}
inline bool create_directory(const path& p){error_code code;bool result=create_directory(p,code);if(code)cx::rt::native_fs_detail::raise("create_directory",p,code);return result;}
inline bool create_directory(const path& p,const path& existing,error_code& code)noexcept{
    auto attrs=status(existing,code);
    if(code)return false;
    if(!is_directory(attrs)){cx::rt::native_fs_detail::error(code,CX_ENOTDIR);return false;}
    bool created=false;
    cx::rt::native_fs_detail::error(code,cx_fs_create_directory_mode(
        p.c_str(),p.native().size(),unsigned(attrs.permissions()),&created));
    return created;
}
inline bool create_directory(const path& p,const path& existing){
    error_code code;
    bool created=create_directory(p,existing,code);
    if(code)cx::rt::native_fs_detail::raise("create_directory",p,existing,code);
    return created;
}
inline bool create_directories(const path& p,error_code& code){
    if(p.empty()){cx::rt::native_fs_detail::error(code,CX_EINVAL);return false;}
    auto existing=status(p,code);
    if(code&&code.value()!=CX_ENOENT)return false;
    if(is_directory(existing))return false;
    if(exists(existing)){cx::rt::native_fs_detail::error(code,CX_ENOTDIR);return false;}
    path current=p.root_path();bool created=false;
    for(const auto& part:p.relative_path()){
        if(part.empty())continue;
        current/=part;
        if(create_directory(current,code))created=true;
        if(code)return false;
    }
    code.clear();return created;
}
inline bool create_directories(const path& p){error_code code;bool result=create_directories(p,code);if(code)cx::rt::native_fs_detail::raise("create_directories",p,code);return result;}
inline bool remove(const path& p,error_code& code)noexcept{
    bool removed=false;cx::rt::native_fs_detail::error(code,cx_fs_remove(p.c_str(),p.native().size(),&removed));return removed;
}
inline bool remove(const path& p){error_code code;bool result=remove(p,code);if(code)cx::rt::native_fs_detail::raise("remove",p,code);return result;}
inline void rename(const path& from,const path& to,error_code& code)noexcept{cx::rt::native_fs_detail::error(code,cx_fs_rename(from.c_str(),from.native().size(),to.c_str(),to.native().size()));}
inline void rename(const path& from,const path& to){error_code code;rename(from,to,code);if(code)cx::rt::native_fs_detail::raise("rename",from,to,code);}
inline bool copy_file(const path& from,const path& to,copy_options options,error_code& code)noexcept{
    bool copied=false;cx::rt::native_fs_detail::error(code,cx_fs_copy_file(from.c_str(),from.native().size(),to.c_str(),to.native().size(),unsigned(options),&copied));return copied;
}
inline bool copy_file(const path& from,const path& to,error_code& code)noexcept{return copy_file(from,to,copy_options::none,code);}
inline bool copy_file(const path& from,const path& to,copy_options options){error_code code;bool result=copy_file(from,to,options,code);if(code)cx::rt::native_fs_detail::raise("copy_file",from,to,code);return result;}
inline bool copy_file(const path& from,const path& to){return copy_file(from,to,copy_options::none);}
}

// The selected C++ filesystem expresses Linux mtimes as signed nanoseconds
// since 2174-01-01 UTC. CX persists these ticks in receipts shared with the
// Linux GNU toolchain. Keep the clock distinct from the Unix epoch.
namespace std::chrono {
struct file_clock {
    using duration=nanoseconds;
    using rep=duration::rep;
    using period=duration::period;
    using time_point=chrono::time_point<file_clock,duration>;
    static constexpr bool is_steady=false;
    static constexpr long epoch_seconds=6437664000L;
    static time_point now() noexcept {
        unsigned long long ticks;
        if(!cx::native::read_realtime_ns(ticks))__builtin_trap();
        const __int128 shifted=__int128(ticks)-__int128(epoch_seconds)*1000000000;
        if(shifted>numeric_limits<rep>::max())__builtin_trap();
        return time_point(duration(static_cast<rep>(shifted)));
    }
};
}
namespace std::filesystem {
using file_time_type=chrono::file_clock::time_point;
inline file_time_type last_write_time(const path& p,error_code& ec) noexcept {
    cx_fs_info info{};
    const int status=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    if(status){
        cx::rt::native_fs_detail::error(ec,status);
        return file_time_type::min();
    }
    using rep=file_time_type::rep;
    const __int128 delta=__int128(info.modified_seconds)-chrono::file_clock::epoch_seconds;
    const __int128 count=delta*1000000000+info.modified_nanoseconds;
    if(info.modified_nanoseconds>=1000000000 || count<numeric_limits<rep>::min() ||
       count>numeric_limits<rep>::max()){
        cx::rt::native_fs_detail::error(ec,CX_EOVERFLOW);
        return file_time_type::min();
    }
    ec.clear();
    return file_time_type(chrono::nanoseconds(static_cast<rep>(count)));
}
inline file_time_type last_write_time(const path& p) {
    error_code ec;
    const auto result=last_write_time(p,ec);
    if(ec)cx::rt::native_fs_detail::raise("last_write_time",p,ec);
    return result;
}
}
