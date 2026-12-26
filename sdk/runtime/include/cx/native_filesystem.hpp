// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_filesystem_path.hpp>
#include <cx/filesystem_path_native.hpp>
#include <system_error>
// Private exact strong path-error owner; not the public memory closure.
#include <cx/native_shared_ptr.hpp>
#include <cstdint>

namespace std::filesystem {
// Actual metadata values from selected POSIX status. No permission
// mutation or directory-stream facade.
enum class file_type:signed char {none=0,not_found=-1,regular=1,directory=2,symlink=3,block=4,character=5,fifo=6,socket=7,unknown=8};
enum class perms:unsigned {
    none=0,owner_read=0400,owner_write=0200,owner_exec=0100,owner_all=0700,
    group_read=0040,group_write=0020,group_exec=0010,group_all=0070,
    others_read=0004,others_write=0002,others_exec=0001,others_all=0007,
    all=0777,set_uid=04000,set_gid=02000,sticky_bit=01000,mask=07777,unknown=0xffff
};
constexpr perms operator&(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)&unsigned(b));}
constexpr perms operator|(perms a,perms b)noexcept{return static_cast<perms>(unsigned(a)|unsigned(b));}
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
inline bool is_symlink(const path& p,error_code& ec)noexcept{return is_symlink(symlink_status(p,ec));}
inline bool is_symlink(const path& p){return is_symlink(symlink_status(p));}
inline uintmax_t file_size(const path& p,error_code& ec)noexcept{
    cx_fs_info info{};int result=cx_fs_status(p.c_str(),p.native().size(),true,&info);
    if(!result&&info.type!=CX_FS_REGULAR)result=info.type==CX_FS_DIRECTORY?CX_EISDIR:CX_EINVAL;
    cx::rt::native_fs_detail::error(ec,result);return result?static_cast<uintmax_t>(-1):info.size;
}
inline uintmax_t file_size(const path& p){error_code ec;auto n=file_size(p,ec);if(ec)cx::rt::native_fs_detail::raise("file_size",p,ec);return n;}
inline path current_path(error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_current_path(&r.data,&r.size));return ec?path():r.take();}
inline path current_path(){error_code ec;auto p=current_path(ec);if(ec)cx::rt::native_fs_detail::raise("current_path",path(),ec);return p;}
inline void current_path(const path& p,error_code& ec)noexcept{cx::rt::native_fs_detail::error(ec,cx_fs_set_current_path(p.c_str(),p.native().size()));}
inline void current_path(const path& p){error_code ec;current_path(p,ec);if(ec)cx::rt::native_fs_detail::raise("current_path",p,ec);}
inline path absolute(const path& p,error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_absolute(p.c_str(),p.native().size(),&r.data,&r.size));return ec?path():r.take();}
inline path absolute(const path& p){error_code ec;auto result=absolute(p,ec);if(ec)cx::rt::native_fs_detail::raise("absolute",p,ec);return result;}
inline path canonical(const path& p,error_code& ec){cx::rt::native_fs_detail::returned_path r;cx::rt::native_fs_detail::error(ec,cx_fs_canonical(p.c_str(),p.native().size(),&r.data,&r.size));return ec?path():r.take();}
inline path canonical(const path& p){error_code ec;auto result=canonical(p,ec);if(ec)cx::rt::native_fs_detail::raise("canonical",p,ec);return result;}
}
