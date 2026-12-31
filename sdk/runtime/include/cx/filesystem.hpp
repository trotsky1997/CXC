// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/filesystem.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_FILESYSTEM
#define _GLIBCXX_FILESYSTEM 1
#endif
#include "filesystem_path.hpp"
#include <cstdint>

namespace std::filesystem {
enum class file_type : signed char {none=0,not_found=-1,regular=1,directory=2,symlink=3,block=4,character=5,fifo=6,socket=7,unknown=8};
enum class perms : unsigned {
    none=0,owner_read=0400,owner_write=0200,owner_exec=0100,owner_all=0700,
    group_read=0040,group_write=0020,group_exec=0010,group_all=0070,
    others_read=0004,others_write=0002,others_exec=0001,others_all=0007,
    all=0777,set_uid=04000,set_gid=02000,sticky_bit=01000,mask=07777,unknown=0xffff
};
enum class copy_options : unsigned {none=0,skip_existing=1,overwrite_existing=2,update_existing=4,
    recursive=8,copy_symlinks=16,skip_symlinks=32,directories_only=64,create_symlinks=128,create_hard_links=256};
constexpr perms operator|(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)|unsigned(b));}
constexpr perms operator&(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)&unsigned(b));}
constexpr perms operator^(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)^unsigned(b));}
constexpr perms operator~(perms a)noexcept{return static_cast<perms>(~unsigned(a));}
constexpr perms& operator|=(perms& a,perms b)noexcept{return a=a|b;}
constexpr perms& operator&=(perms& a,perms b)noexcept{return a=a&b;}
constexpr perms& operator^=(perms& a,perms b)noexcept{return a=a^b;}
constexpr copy_options operator|(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)|unsigned(b));}
constexpr copy_options operator&(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)&unsigned(b));}
constexpr copy_options operator^(copy_options a,copy_options b)noexcept{return static_cast<copy_options>(unsigned(a)^unsigned(b));}
constexpr copy_options operator~(copy_options a)noexcept{return static_cast<copy_options>(~unsigned(a));}
constexpr copy_options& operator|=(copy_options& a,copy_options b)noexcept{return a=a|b;}
constexpr copy_options& operator&=(copy_options& a,copy_options b)noexcept{return a=a&b;}
constexpr copy_options& operator^=(copy_options& a,copy_options b)noexcept{return a=a^b;}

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
    shared_ptr<const paths> paths_;
    static const filesystem::path& empty_path()noexcept{static const filesystem::path empty;return empty;}
public:
    filesystem_error(const std::string& text,error_code code):system_error(code,text){}
    filesystem_error(const std::string& text,const filesystem::path& first,error_code code):system_error(code,text),paths_(make_shared<const paths>(first,filesystem::path())){}
    filesystem_error(const std::string& text,const filesystem::path& first,const filesystem::path& second,error_code code)
        :system_error(code,text),paths_(make_shared<const paths>(first,second)){}
    filesystem_error(const filesystem_error&)noexcept=default;
    filesystem_error& operator=(const filesystem_error&)noexcept=default;
    const filesystem::path& path1()const noexcept{return paths_?paths_->first:empty_path();}
    const filesystem::path& path2()const noexcept{return paths_?paths_->second:empty_path();}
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
namespace cx::detail::fs {
inline void error(std::error_code& code,int value)noexcept {
    if(value)code.assign(value,std::system_category());else code.clear();
}
[[noreturn]] inline void raise(const char* operation,const std::filesystem::path& first,std::error_code code) {
#if defined(__cpp_exceptions)
    throw std::filesystem::filesystem_error(operation,first,code);
#else
    (void)operation;(void)first;(void)code;std::terminate();
#endif
}
[[noreturn]] inline void raise(const char* operation,const std::filesystem::path& first,const std::filesystem::path& second,std::error_code code) {
#if defined(__cpp_exceptions)
    throw std::filesystem::filesystem_error(operation,first,second,code);
#else
    (void)operation;(void)first;(void)second;(void)code;std::terminate();
#endif
}
inline std::filesystem::file_status status(const std::filesystem::path& path,bool follow,std::error_code& code)noexcept {
    cx_fs_info info{};const int result=cx_fs_status(path.c_str(),path.native().size(),follow,&info);
    if(result==CX_ENOENT||result==CX_ENOTDIR){error(code,result);return std::filesystem::file_status(std::filesystem::file_type::not_found);}
    error(code,result);if(result)return {};
    return std::filesystem::file_status(static_cast<std::filesystem::file_type>(info.type),static_cast<std::filesystem::perms>(info.permissions));
}
struct returned_path {
    cx_fs_char* data=nullptr;
    std::size_t size=0;
    ~returned_path(){cx_fs_free(data);}
    std::filesystem::path take()const{return std::filesystem::path(std::basic_string_view<cx_fs_char>(data,size));}
};
}
namespace std::filesystem {
inline file_status status(const path& p,error_code& code)noexcept{return cx::detail::fs::status(p,true,code);}
inline file_status symlink_status(const path& p,error_code& code)noexcept{return cx::detail::fs::status(p,false,code);}
inline file_status status(const path& p){error_code code;auto result=status(p,code);if(result.type()==file_type::none)cx::detail::fs::raise("status",p,code);return result;}
inline file_status symlink_status(const path& p){error_code code;auto result=symlink_status(p,code);if(result.type()==file_type::none)cx::detail::fs::raise("symlink_status",p,code);return result;}
inline bool exists(const path& p,error_code& code)noexcept{auto result=status(p,code);if(status_known(result))code.clear();return exists(result);}
inline bool exists(const path& p){return exists(status(p));}
inline bool is_regular_file(const path& p,error_code& code)noexcept{return is_regular_file(status(p,code));}
inline bool is_regular_file(const path& p){return is_regular_file(status(p));}
inline bool is_directory(const path& p,error_code& code)noexcept{return is_directory(status(p,code));}
inline bool is_directory(const path& p){return is_directory(status(p));}
inline bool is_symlink(const path& p,error_code& code)noexcept{return is_symlink(symlink_status(p,code));}
inline bool is_symlink(const path& p){return is_symlink(symlink_status(p));}
inline bool is_block_file(const path& p,error_code& code)noexcept{return is_block_file(status(p,code));}
inline bool is_block_file(const path& p){return is_block_file(status(p));}
inline bool is_character_file(const path& p,error_code& code)noexcept{return is_character_file(status(p,code));}
inline bool is_character_file(const path& p){return is_character_file(status(p));}
inline bool is_fifo(const path& p,error_code& code)noexcept{return is_fifo(status(p,code));}
inline bool is_fifo(const path& p){return is_fifo(status(p));}
inline bool is_socket(const path& p,error_code& code)noexcept{return is_socket(status(p,code));}
inline bool is_socket(const path& p){return is_socket(status(p));}
inline bool is_other(const path& p,error_code& code)noexcept{return is_other(status(p,code));}
inline bool is_other(const path& p){return is_other(status(p));}
inline uintmax_t file_size(const path& p,error_code& code)noexcept{
    cx_fs_info info{};int result=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    if(!result&&info.type!=CX_FS_REGULAR)result=info.type==CX_FS_DIRECTORY?CX_EISDIR:CX_EINVAL;
    cx::detail::fs::error(code,result);return result?uintmax_t(-1):static_cast<uintmax_t>(info.size);
}
inline uintmax_t file_size(const path& p){error_code code;auto size=file_size(p,code);if(code)cx::detail::fs::raise("file_size",p,code);return size;}
inline uintmax_t hard_link_count(const path& p,error_code& code)noexcept{
    cx_fs_info info{};int result=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    cx::detail::fs::error(code,result);return result?uintmax_t(-1):static_cast<uintmax_t>(info.links);
}
inline uintmax_t hard_link_count(const path& p){error_code code;auto links=hard_link_count(p,code);if(code)cx::detail::fs::raise("hard_link_count",p,code);return links;}
inline bool equivalent(const path& first,const path& second,error_code& code)noexcept{
    cx_fs_info a{},b{};int result=cx_fs_status(first.c_str(),first.native().size(),true,&a);
    if(!result)result=cx_fs_status(second.c_str(),second.native().size(),true,&b);
    cx::detail::fs::error(code,result);return !result&&a.device==b.device&&a.inode==b.inode;
}
inline bool equivalent(const path& first,const path& second){error_code code;bool result=equivalent(first,second,code);if(code)cx::detail::fs::raise("equivalent",first,second,code);return result;}
inline bool create_directory(const path& p,error_code& code)noexcept{
    bool created=false;cx::detail::fs::error(code,cx_fs_create_directory(p.c_str(),p.native().size(),&created));return created;
}
inline bool create_directory(const path& p){error_code code;bool result=create_directory(p,code);if(code)cx::detail::fs::raise("create_directory",p,code);return result;}
inline bool create_directory(const path& p,const path& existing,error_code& code)noexcept{
    auto attrs=status(existing,code);
    if(code)return false;
    if(!is_directory(attrs)){cx::detail::fs::error(code,CX_ENOTDIR);return false;}
    bool created=false;
    cx::detail::fs::error(code,cx_fs_create_directory_mode(
        p.c_str(),p.native().size(),unsigned(attrs.permissions()),&created));
    return created;
}
inline bool create_directory(const path& p,const path& existing){
    error_code code;
    bool created=create_directory(p,existing,code);
    if(code)cx::detail::fs::raise("create_directory",p,existing,code);
    return created;
}
inline bool create_directories(const path& p,error_code& code){
    if(p.empty()){cx::detail::fs::error(code,CX_ENOENT);return false;}
    auto existing=status(p,code);if(existing.type()==file_type::not_found)code.clear();else if(code)return false;if(is_directory(existing))return false;
    if(exists(existing)){cx::detail::fs::error(code,CX_ENOTDIR);return false;}
    path current=p.root_path();bool created=false;
    for(const auto& part:p.relative_path()){
        if(part.empty())continue;current/=part;created=create_directory(current,code);if(code)return false;
    }
    code.clear();return created;
}
inline bool create_directories(const path& p){error_code code;bool result=create_directories(p,code);if(code)cx::detail::fs::raise("create_directories",p,code);return result;}
inline bool remove(const path& p,error_code& code)noexcept{
    bool removed=false;cx::detail::fs::error(code,cx_fs_remove(p.c_str(),p.native().size(),&removed));return removed;
}
inline bool remove(const path& p){error_code code;bool result=remove(p,code);if(code)cx::detail::fs::raise("remove",p,code);return result;}
inline void rename(const path& from,const path& to,error_code& code)noexcept{cx::detail::fs::error(code,cx_fs_rename(from.c_str(),from.native().size(),to.c_str(),to.native().size()));}
inline void rename(const path& from,const path& to){error_code code;rename(from,to,code);if(code)cx::detail::fs::raise("rename",from,to,code);}
inline void resize_file(const path& p,uintmax_t length,error_code& code)noexcept{cx::detail::fs::error(code,cx_fs_resize(p.c_str(),p.native().size(),length));}
inline void resize_file(const path& p,uintmax_t length){error_code code;resize_file(p,length,code);if(code)cx::detail::fs::raise("resize_file",p,code);}
inline bool copy_file(const path& from,const path& to,copy_options options,error_code& code)noexcept{
    bool copied=false;cx::detail::fs::error(code,cx_fs_copy_file(from.c_str(),from.native().size(),to.c_str(),to.native().size(),unsigned(options),&copied));return copied;
}
inline bool copy_file(const path& from,const path& to,error_code& code)noexcept{return copy_file(from,to,copy_options::none,code);}
inline bool copy_file(const path& from,const path& to,copy_options options){error_code code;bool result=copy_file(from,to,options,code);if(code)cx::detail::fs::raise("copy_file",from,to,code);return result;}
inline bool copy_file(const path& from,const path& to){return copy_file(from,to,copy_options::none);}
inline path current_path(error_code& code){cx::detail::fs::returned_path result;cx::detail::fs::error(code,cx_fs_current_path(&result.data,&result.size));return code?path():result.take();}
inline path current_path(){error_code code;auto result=current_path(code);if(code)cx::detail::fs::raise("current_path",path(),code);return result;}
inline void current_path(const path& p,error_code& code)noexcept{cx::detail::fs::error(code,cx_fs_set_current_path(p.c_str(),p.native().size()));}
inline void current_path(const path& p){error_code code;current_path(p,code);if(code)cx::detail::fs::raise("current_path",p,code);}
inline path absolute(const path& p,error_code& code){cx::detail::fs::returned_path result;cx::detail::fs::error(code,cx_fs_absolute(p.c_str(),p.native().size(),&result.data,&result.size));return code?path():result.take();}
inline path absolute(const path& p){error_code code;auto result=absolute(p,code);if(code)cx::detail::fs::raise("absolute",p,code);return result;}
inline path temp_directory_path(error_code& code){
    cx::detail::fs::returned_path native;cx::detail::fs::error(code,cx_fs_temp_path(&native.data,&native.size));if(code)return {};
    auto result=native.take();auto state=status(result,code);if(!code&&!is_directory(state))cx::detail::fs::error(code,exists(state)?CX_ENOTDIR:CX_ENOENT);
    return code?path():result;
}
inline path temp_directory_path(){error_code code;auto result=temp_directory_path(code);if(code)cx::detail::fs::raise("temp_directory_path",path(),code);return result;}
}
#include "filesystem_directory.hpp"
