// SPDX-License-Identifier: Apache-2.0
#pragma once
#if defined(CX_NATIVE_SELECTED_DIRECTORY)
#include "native_filesystem.hpp"
namespace cx::detail::fs {
using cx::rt::native_fs_detail::error;
using cx::rt::native_fs_detail::raise;
using cx::rt::native_fs_detail::returned_path;
}
#else
#include "filesystem.hpp"
#endif

namespace std::filesystem {
enum class directory_options:unsigned {none=0,follow_directory_symlink=1,skip_permission_denied=2};
constexpr directory_options operator|(directory_options a,directory_options b)noexcept{return static_cast<directory_options>(unsigned(a)|unsigned(b));}
constexpr directory_options operator&(directory_options a,directory_options b)noexcept{return static_cast<directory_options>(unsigned(a)&unsigned(b));}
constexpr directory_options operator^(directory_options a,directory_options b)noexcept{return static_cast<directory_options>(unsigned(a)^unsigned(b));}
constexpr directory_options operator~(directory_options a)noexcept{return static_cast<directory_options>(~unsigned(a));}
constexpr directory_options& operator|=(directory_options& a,directory_options b)noexcept{return a=a|b;}
constexpr directory_options& operator&=(directory_options& a,directory_options b)noexcept{return a=a&b;}
constexpr directory_options& operator^=(directory_options& a,directory_options b)noexcept{return a=a^b;}

class directory_iterator;
class directory_entry {
    filesystem::path path_;
    file_status cached_;
    error_code cache_error_;
    bool has_cache_=false;
    friend class directory_iterator;
    void from_iterator(filesystem::path value){path_=std::move(value);has_cache_=false;cache_error_.clear();}
public:
    directory_entry()noexcept=default;
    explicit directory_entry(const filesystem::path& p):path_(p){refresh();}
    directory_entry(const filesystem::path& p,error_code& code):path_(p){refresh(code);}
    void assign(const filesystem::path& p){path_=p;refresh();}
    void assign(const filesystem::path& p,error_code& code){path_=p;refresh(code);}
    void replace_filename(const filesystem::path& p){path_.replace_filename(p);refresh();}
    void replace_filename(const filesystem::path& p,error_code& code){path_.replace_filename(p);refresh(code);}
    void refresh(error_code& code)noexcept{cached_=filesystem::symlink_status(path_,code);cache_error_=code;has_cache_=status_known(cached_);}
    void refresh(){error_code code;refresh(code);if(code)cx::detail::fs::raise("directory_entry::refresh",path_,code);}
    const filesystem::path& path()const noexcept{return path_;}
    operator const filesystem::path&()const noexcept{return path_;}
    file_status symlink_status(error_code& code)const noexcept{
        if(has_cache_){code=cache_error_;return cached_;}return filesystem::symlink_status(path_,code);
    }
    file_status status(error_code& code)const noexcept{
        if(has_cache_&&!filesystem::is_symlink(cached_)){code=cache_error_;return cached_;}return filesystem::status(path_,code);
    }
    file_status status()const{error_code code;auto result=status(code);if(result.type()==file_type::none)cx::detail::fs::raise("directory_entry::status",path_,code);return result;}
    file_status symlink_status()const{error_code code;auto result=symlink_status(code);if(result.type()==file_type::none)cx::detail::fs::raise("directory_entry::symlink_status",path_,code);return result;}
    bool exists(error_code& code)const noexcept{auto state=status(code);if(status_known(state))code.clear();return filesystem::exists(state);}
    bool exists()const{return filesystem::exists(status());}
    bool is_directory(error_code& code)const noexcept{return filesystem::is_directory(status(code));}
    bool is_directory()const{return filesystem::is_directory(status());}
    bool is_regular_file(error_code& code)const noexcept{return filesystem::is_regular_file(status(code));}
    bool is_regular_file()const{return filesystem::is_regular_file(status());}
    bool is_symlink(error_code& code)const noexcept{return filesystem::is_symlink(symlink_status(code));}
    bool is_symlink()const{return filesystem::is_symlink(symlink_status());}
    bool is_block_file(error_code& code)const noexcept{return filesystem::is_block_file(status(code));}
    bool is_block_file()const{return filesystem::is_block_file(status());}
    bool is_character_file(error_code& code)const noexcept{return filesystem::is_character_file(status(code));}
    bool is_character_file()const{return filesystem::is_character_file(status());}
    bool is_fifo(error_code& code)const noexcept{return filesystem::is_fifo(status(code));}
    bool is_fifo()const{return filesystem::is_fifo(status());}
    bool is_socket(error_code& code)const noexcept{return filesystem::is_socket(status(code));}
    bool is_socket()const{return filesystem::is_socket(status());}
    bool is_other(error_code& code)const noexcept{return filesystem::is_other(status(code));}
    bool is_other()const{return filesystem::is_other(status());}
    uintmax_t file_size(error_code& code)const noexcept{return filesystem::file_size(path_,code);}
    uintmax_t file_size()const{return filesystem::file_size(path_);}
    uintmax_t hard_link_count(error_code& code)const noexcept{return filesystem::hard_link_count(path_,code);}
    uintmax_t hard_link_count()const{return filesystem::hard_link_count(path_);}
    friend bool operator==(const directory_entry& a,const directory_entry& b)noexcept{return a.path_==b.path_;}
    friend strong_ordering operator<=>(const directory_entry& a,const directory_entry& b)noexcept{return a.path_<=>b.path_;}
};

class directory_iterator {
    struct state {
        filesystem::path root;
        directory_entry entry;
        cx_fs_directory* directory=nullptr;
        bool ended=false;
        explicit state(const filesystem::path& p):root(p){}
        void finish()noexcept{ended=true;auto* previous=directory;directory=nullptr;cx_fs_directory_close(previous);}
        ~state(){cx_fs_directory_close(directory);}
    };
    shared_ptr<state> state_;
    bool ended()const noexcept{return !state_||state_->ended;}
    void read(error_code& code){
        cx::detail::fs::returned_path name;int type=CX_FS_NONE;
        const int error=cx_fs_directory_next(state_->directory,&name.data,&name.size,&type);
        cx::detail::fs::error(code,error);
        if(error||!name.data){state_->finish();return;}
        // The name owns its storage across allocation and path construction.
        // No metadata query is required to publish an enumerated entry.
        try {state_->entry.from_iterator(state_->root/name.take());}
        catch(...){state_->finish();throw;}
    }
    void initialize(const filesystem::path& p,directory_options options,error_code& code){
        if(unsigned(options)&~3u){cx::detail::fs::error(code,CX_EINVAL);return;}
        auto staged=make_shared<state>(p);
        const int error=cx_fs_directory_open(p.c_str(),p.native().size(),&staged->directory);
        if(error){
            if(error==CX_EACCES&&(options&directory_options::skip_permission_denied)!=directory_options::none)code.clear();
            else cx::detail::fs::error(code,error);
            return;
        }
        state_=std::move(staged);read(code);
    }
public:
    using value_type=directory_entry;
    using difference_type=ptrdiff_t;
    using reference=const directory_entry&;
    using pointer=const directory_entry*;
    using iterator_category=input_iterator_tag;
    using iterator_concept=input_iterator_tag;
    directory_iterator()noexcept=default;
    explicit directory_iterator(const filesystem::path& p):directory_iterator(p,directory_options::none){}
    directory_iterator(const filesystem::path& p,directory_options options){error_code code;initialize(p,options,code);if(code)cx::detail::fs::raise("directory_iterator",p,code);}
    directory_iterator(const filesystem::path& p,error_code& code):directory_iterator(p,directory_options::none,code){}
    directory_iterator(const filesystem::path& p,directory_options options,error_code& code){initialize(p,options,code);}
    reference operator*()const noexcept{return state_->entry;}
    pointer operator->()const noexcept{return &state_->entry;}
    directory_iterator& increment(error_code& code){if(ended()){code.clear();return *this;}read(code);return *this;}
    directory_iterator& operator++(){error_code code;increment(code);if(code)cx::detail::fs::raise("directory_iterator::increment",state_->root,code);return *this;}
    struct postincrement_proxy {directory_entry entry;const directory_entry& operator*()const noexcept{return entry;}const directory_entry* operator->()const noexcept{return &entry;}};
    postincrement_proxy operator++(int){postincrement_proxy old{**this};++*this;return old;}
    friend bool operator==(const directory_iterator& a,const directory_iterator& b)noexcept{
        return a.ended()||b.ended()?a.ended()&&b.ended():a.state_.get()==b.state_.get();
    }
};
inline directory_iterator begin(directory_iterator value)noexcept{return value;}
inline directory_iterator end(const directory_iterator&)noexcept{return {};}
inline bool is_empty(const path& p,error_code& code){
    auto state=filesystem::status(p,code);if(code)return false;
    if(filesystem::is_regular_file(state))return filesystem::file_size(p,code)==0&&!code;
    if(filesystem::is_directory(state)){directory_iterator first(p,code);return !code&&first==directory_iterator();}
    cx::detail::fs::error(code,CX_EINVAL);return false;
}
inline bool is_empty(const path& p){error_code code;bool result=is_empty(p,code);if(code)cx::detail::fs::raise("is_empty",p,code);return result;}
}
#if !defined(CX_NATIVE_SELECTED_DIRECTORY)
namespace std::ranges {
template<>inline constexpr bool enable_borrowed_range<std::filesystem::directory_iterator> = true;
template<>inline constexpr bool enable_view<std::filesystem::directory_iterator> = true;
}
#endif
