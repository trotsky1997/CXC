// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected Native system_error requires freestanding Linux x64"
#endif
#include <cx/errno.hpp>
#include <stdexcept>
#include <type_traits>
#include <compare>

// Finite ordinary Native error identity and owned diagnostic text.
// The existing CX errno group equals these Linux selected POSIX values.
// No generic user enum conversion, formatting, hash or constexpr claim.
namespace std {
enum class errc : int {
    operation_not_permitted=CX_EPERM,
    no_such_file_or_directory=CX_ENOENT,
    interrupted=CX_EINTR,
    io_error=CX_EIO,
    bad_file_descriptor=CX_EBADF,
    resource_unavailable_try_again=CX_EAGAIN,
    not_enough_memory=CX_ENOMEM,
    permission_denied=CX_EACCES,
    device_or_resource_busy=CX_EBUSY,
    file_exists=CX_EEXIST,
    cross_device_link=CX_EXDEV,
    no_such_device=CX_ENODEV,
    not_a_directory=CX_ENOTDIR,
    is_a_directory=CX_EISDIR,
    invalid_argument=CX_EINVAL,
    too_many_files_open_in_system=CX_ENFILE,
    too_many_files_open=CX_EMFILE,
    file_too_large=CX_EFBIG,
    no_space_on_device=CX_ENOSPC,
    invalid_seek=CX_ESPIPE,
    read_only_file_system=CX_EROFS,
    too_many_links=CX_EMLINK,
    broken_pipe=CX_EPIPE,
    argument_out_of_domain=CX_EDOM,
    result_out_of_range=CX_ERANGE,
    resource_deadlock_would_occur=CX_EDEADLK,
    filename_too_long=CX_ENAMETOOLONG,
    no_lock_available=CX_ENOLCK,
    function_not_supported=CX_ENOSYS,
    directory_not_empty=CX_ENOTEMPTY,
    too_many_symbolic_link_levels=CX_ELOOP,
    value_too_large=CX_EOVERFLOW,
    illegal_byte_sequence=CX_EILSEQ,
    operation_canceled=CX_ECANCELED
};
template<class E> struct is_error_code_enum : false_type {};
template<class E> struct is_error_condition_enum : false_type {};
template<> struct is_error_condition_enum<errc> : true_type {};
template<class E> inline constexpr bool is_error_code_enum_v=is_error_code_enum<E>::value;
template<class E> inline constexpr bool is_error_condition_enum_v=is_error_condition_enum<E>::value;
class error_code;
class error_condition;
class error_category {
protected:
    constexpr error_category() noexcept=default;
public:
    error_category(const error_category&)=delete;
    error_category& operator=(const error_category&)=delete;
    virtual ~error_category() noexcept;
    virtual const char* name() const noexcept=0;
    virtual string message(int value) const=0;
    virtual error_condition default_error_condition(int value) const noexcept;
    virtual bool equivalent(int code,const error_condition& condition) const noexcept;
    virtual bool equivalent(const error_code& code,int condition) const noexcept;
    bool operator==(const error_category& other) const noexcept{return this==&other;}
    strong_ordering operator<=>(const error_category& other) const noexcept;
};
const error_category& generic_category() noexcept;
const error_category& system_category() noexcept;
error_code make_error_code(errc value) noexcept;
error_condition make_error_condition(errc value) noexcept;
class error_code {
    int value_=0;
    const error_category* category_=&system_category();
public:
    error_code() noexcept=default;
    error_code(int value,const error_category& category) noexcept:value_(value),category_(&category){}
    void assign(int value,const error_category& category) noexcept {value_=value;category_=&category;}
    void clear() noexcept {assign(0,system_category());}
    int value()const noexcept{return value_;}
    const error_category& category()const noexcept{return *category_;}
    error_condition default_error_condition() const noexcept;
    string message() const;
    explicit operator bool()const noexcept{return value_!=0;}
    friend bool operator==(const error_code& a,const error_code& b)noexcept{return a.value_==b.value_&&a.category_==b.category_;}
    friend strong_ordering operator<=>(const error_code& a,const error_code& b) noexcept;
};
class error_condition {
    int value_=0;
    const error_category* category_=&generic_category();
public:
    error_condition() noexcept=default;
    error_condition(int value,const error_category& category) noexcept:value_(value),category_(&category){}
    error_condition(errc value) noexcept:error_condition(static_cast<int>(value),generic_category()){}
    error_condition& operator=(errc value)noexcept{assign(static_cast<int>(value),generic_category());return *this;}
    void assign(int value,const error_category& category) noexcept {value_=value;category_=&category;}
    void clear() noexcept {assign(0,generic_category());}
    int value()const noexcept{return value_;}
    const error_category& category()const noexcept{return *category_;}
    string message() const;
    explicit operator bool()const noexcept{return value_!=0;}
    friend bool operator==(const error_condition& a,const error_condition& b)noexcept{return a.value_==b.value_&&a.category_==b.category_;}
    friend strong_ordering operator<=>(const error_condition& a,const error_condition& b) noexcept;
};
bool operator==(const error_code& code,const error_condition& condition)noexcept;
class system_error : public runtime_error {
    error_code code_;
    static string describe(error_code,const char*,size_t);
public:
    system_error(error_code,const string&);
    system_error(error_code,const char*);
    explicit system_error(error_code);
    system_error(int,const error_category&,const string&);
    system_error(int,const error_category&,const char*);
    system_error(int,const error_category&);
    system_error(const system_error&) noexcept;
    system_error& operator=(const system_error&) noexcept;
    ~system_error() noexcept override;
    const error_code& code()const noexcept{return code_;}
    const char* what()const noexcept override;
};
}
