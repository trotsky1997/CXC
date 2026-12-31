// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_system_error.hpp"
#include <cx/error_text.hpp>

namespace {
// Reuse the finite CX errno vocabulary previously used by system_error.
// Unknown values never acquire a false generic identity.
bool known(int value) noexcept {
    switch(value) {
    case 0: return true;
    case CX_EPERM: return true;
    case CX_ENOENT: return true;
    case CX_EINTR: return true;
    case CX_EIO: return true;
    case CX_EBADF: return true;
    case CX_EAGAIN: return true;
    case CX_ENOMEM: return true;
    case CX_EACCES: return true;
    case CX_EBUSY: return true;
    case CX_EEXIST: return true;
    case CX_EXDEV: return true;
    case CX_ENODEV: return true;
    case CX_ENOTDIR: return true;
    case CX_EISDIR: return true;
    case CX_EINVAL: return true;
    case CX_ENFILE: return true;
    case CX_EMFILE: return true;
    case CX_EFBIG: return true;
    case CX_ENOSPC: return true;
    case CX_ESPIPE: return true;
    case CX_EROFS: return true;
    case CX_EMLINK: return true;
    case CX_EPIPE: return true;
    case CX_EDOM: return true;
    case CX_ERANGE: return true;
    case CX_EDEADLK: return true;
    case CX_ENAMETOOLONG: return true;
    case CX_ENOLCK: return true;
    case CX_ENOSYS: return true;
    case CX_ENOTEMPTY: return true;
    case CX_ELOOP: return true;
    case CX_EOVERFLOW: return true;
    case CX_EILSEQ: return true;
    case CX_ECANCELED: return true;
    default:return false;
    }
}
struct errno_restore {
    int saved=*cx_errno_location();
    ~errno_restore() noexcept{*cx_errno_location()=saved;}
};
std::string real_message(int value) {
    errno_restore guard;
    std::string text;
    if(!cx::rt::native_char_string_access::try_copy_c_string(text,cx_strerror(value)))
        throw std::bad_alloc{};
    return text;
}
class generic_category_impl final : public std::error_category {
public:
    const char* name()const noexcept override{return "generic";}
    std::string message(int value)const override{return real_message(known(value)?value:-1);}
};
class system_category_impl final : public std::error_category {
public:
    const char* name()const noexcept override{return "system";}
    std::string message(int value)const override{return real_message(value);}
    std::error_condition default_error_condition(int value)const noexcept override {
        if(known(value)) return std::error_condition(value,std::generic_category());
        return std::error_condition(value,*this);
    }
};
std::strong_ordering compare_int(int a,int b) noexcept {
    if(a<b)return std::strong_ordering::less;
    if(a>b)return std::strong_ordering::greater;
    return std::strong_ordering::equal;
}
}
namespace std {
error_category::~error_category() noexcept=default;
const error_category& generic_category() noexcept {
    static generic_category_impl instance;
    return instance;
}
const error_category& system_category() noexcept {
    static system_category_impl instance;
    return instance;
}
error_condition error_category::default_error_condition(int value)const noexcept{return {value,*this};}
bool error_category::equivalent(int code,const error_condition& condition)const noexcept{return default_error_condition(code)==condition;}
bool error_category::equivalent(const error_code& code,int condition)const noexcept{return code.category()==*this&&code.value()==condition;}
strong_ordering error_category::operator<=>(const error_category& other)const noexcept {
    // The selected flat Linux x64 address representation admits this total
    // category identity order without unrelated pointer comparisons.
    const auto a=reinterpret_cast<__UINTPTR_TYPE__>(this);
    const auto b=reinterpret_cast<__UINTPTR_TYPE__>(&other);
    if(a<b)return strong_ordering::less;
    if(a>b)return strong_ordering::greater;
    return strong_ordering::equal;
}
error_code make_error_code(errc value)noexcept{return {static_cast<int>(value),generic_category()};}
error_condition make_error_condition(errc value)noexcept{return {static_cast<int>(value),generic_category()};}
error_condition error_code::default_error_condition()const noexcept{return category().default_error_condition(value());}
string error_code::message()const {errno_restore guard;return category().message(value());}
string error_condition::message()const {errno_restore guard;return category().message(value());}
strong_ordering operator<=>(const error_code& a,const error_code& b)noexcept {
    const auto order=a.category()<=>b.category();
    if(order!=0)return order;
    return compare_int(a.value(),b.value());
}
strong_ordering operator<=>(const error_condition& a,const error_condition& b)noexcept {
    const auto order=a.category()<=>b.category();
    if(order!=0)return order;
    return compare_int(a.value(),b.value());
}
bool operator==(const error_code& code,const error_condition& condition)noexcept {
    return code.category().equivalent(code.value(),condition)||condition.category().equivalent(code,condition.value());
}
string system_error::describe(error_code code,const char* prefix,size_t count) {
    errno_restore guard;
    const string reason=code.message();
    string result;
    // Real fallible owner; no public string append that traps on failure.
    if(!cx::rt::native_char_string_access::try_append_bytes(result,prefix,count)||
        (count&&!cx::rt::native_char_string_access::try_append_bytes(result,": ",2))||
        !cx::rt::native_char_string_access::try_append_bytes(result,reason.data(),reason.size()))
        throw bad_alloc{};
    return result;
}
system_error::system_error(error_code code,const string& text)
    :runtime_error(describe(code,text.data(),text.size())),code_(code){}
system_error::system_error(error_code code,const char* text)
    :runtime_error(describe(code,text,char_traits<char>::length(text))),code_(code){}
system_error::system_error(error_code code)
    :runtime_error(describe(code,"",0)),code_(code){}
system_error::system_error(int value,const error_category& category,const string& text)
    :system_error(error_code(value,category),text){}
system_error::system_error(int value,const error_category& category,const char* text)
    :system_error(error_code(value,category),text){}
system_error::system_error(int value,const error_category& category)
    :system_error(error_code(value,category)){}
system_error::system_error(const system_error& other)noexcept:runtime_error(other),code_(other.code_){}
system_error& system_error::operator=(const system_error& other)noexcept {
    runtime_error::operator=(other);code_=other.code_;return *this;
}
system_error::~system_error()noexcept=default;
const char* system_error::what()const noexcept{return runtime_error::what();}
}
