// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/system_error.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_SYSTEM_ERROR
#define _GLIBCXX_SYSTEM_ERROR 1
#endif
#include "string.hpp"
#include "error_text.hpp"
#include "errno.hpp"
#include "stdexcept.hpp"
#include <bits/error_constants.h>
#include <compare>
#include <exception>
#include <type_traits>

namespace std {
class error_code;
class error_condition;
template<class E> struct is_error_code_enum : false_type {};
template<class E> struct is_error_condition_enum : false_type {};
template<> struct is_error_condition_enum<errc> : true_type {};
template<class E> inline constexpr bool is_error_code_enum_v = is_error_code_enum<E>::value;
template<class E> inline constexpr bool is_error_condition_enum_v = is_error_condition_enum<E>::value;

class error_category {
protected:
    constexpr error_category() noexcept = default;
public:
    error_category(const error_category&) = delete;
    error_category& operator=(const error_category&) = delete;
    virtual ~error_category() = default;
    virtual const char* name() const noexcept = 0;
    virtual string message(int value) const = 0;
    virtual error_condition default_error_condition(int value) const noexcept;
    virtual bool equivalent(int value, const error_condition& condition) const noexcept;
    virtual bool equivalent(const error_code& code, int value) const noexcept;
    bool operator==(const error_category& other) const noexcept { return this == &other; }
    strong_ordering operator<=>(const error_category& other) const noexcept {
        return reinterpret_cast<__UINTPTR_TYPE__>(this) <=> reinterpret_cast<__UINTPTR_TYPE__>(&other);
    }
};
const error_category& generic_category() noexcept;
const error_category& system_category() noexcept;
error_code make_error_code(errc value) noexcept;
error_condition make_error_condition(errc value) noexcept;

class error_code {
    int value_ = 0;
    const error_category* category_ = &system_category();
public:
    error_code() noexcept = default;
    error_code(int value, const error_category& category) noexcept : value_(value), category_(&category) {}
    template<class E> requires is_error_code_enum_v<E>
    error_code(E value) noexcept { *this = make_error_code(value); }
    template<class E> requires is_error_code_enum_v<E>
    error_code& operator=(E value) noexcept { return *this = make_error_code(value); }
    void assign(int value, const error_category& category) noexcept { value_ = value; category_ = &category; }
    void clear() noexcept { value_ = 0; category_ = &system_category(); }
    int value() const noexcept { return value_; }
    const error_category& category() const noexcept { return *category_; }
    error_condition default_error_condition() const noexcept;
    string message() const { return category().message(value()); }
    explicit operator bool() const noexcept { return value_ != 0; }
    friend bool operator==(const error_code& a, const error_code& b) noexcept {
        return a.value_ == b.value_ && a.category_ == b.category_;
    }
    friend strong_ordering operator<=>(const error_code& a, const error_code& b) noexcept {
        if (auto order = a.category() <=> b.category(); order != 0) return order;
        return a.value_ <=> b.value_;
    }
};

class error_condition {
    int value_ = 0;
    const error_category* category_ = &generic_category();
public:
    error_condition() noexcept = default;
    error_condition(int value, const error_category& category) noexcept : value_(value), category_(&category) {}
    template<class E> requires is_error_condition_enum_v<E>
    error_condition(E value) noexcept { *this = make_error_condition(value); }
    template<class E> requires is_error_condition_enum_v<E>
    error_condition& operator=(E value) noexcept { return *this = make_error_condition(value); }
    void assign(int value, const error_category& category) noexcept { value_ = value; category_ = &category; }
    void clear() noexcept { value_ = 0; category_ = &generic_category(); }
    int value() const noexcept { return value_; }
    const error_category& category() const noexcept { return *category_; }
    string message() const { return category().message(value()); }
    explicit operator bool() const noexcept { return value_ != 0; }
    friend bool operator==(const error_condition& a, const error_condition& b) noexcept {
        return a.value_ == b.value_ && a.category_ == b.category_;
    }
    friend strong_ordering operator<=>(const error_condition& a, const error_condition& b) noexcept {
        if (auto order = a.category() <=> b.category(); order != 0) return order;
        return a.value_ <=> b.value_;
    }
};

inline error_condition error_category::default_error_condition(int value) const noexcept { return {value, *this}; }
inline bool error_category::equivalent(int value, const error_condition& condition) const noexcept {
    return default_error_condition(value) == condition;
}
inline bool error_category::equivalent(const error_code& code, int value) const noexcept {
    return code.category() == *this && code.value() == value;
}
inline error_condition error_code::default_error_condition() const noexcept { return category().default_error_condition(value_); }
inline bool operator==(const error_code& code, const error_condition& condition) noexcept {
    return code.category().equivalent(code.value(), condition) || condition.category().equivalent(code, condition.value());
}
inline error_code make_error_code(errc value) noexcept { return {static_cast<int>(value), generic_category()}; }
inline error_condition make_error_condition(errc value) noexcept { return {static_cast<int>(value), generic_category()}; }
}

namespace cx::detail::errors {
// The runtime's system category is the CX errno namespace. Generic errc values
// come from the target C++ headers and are translated explicitly, including on
// Windows where several POSIX numbers differ from the Linux ABI.
inline std::errc generic(int value, bool& known) noexcept {
    known = true;
    switch (value) {
    case 0: return std::errc{};
    case CX_EPERM: return std::errc::operation_not_permitted;
    case CX_ENOENT: return std::errc::no_such_file_or_directory;
    case CX_EINTR: return std::errc::interrupted;
    case CX_EIO: return std::errc::io_error;
    case CX_EBADF: return std::errc::bad_file_descriptor;
    case CX_EAGAIN: return std::errc::resource_unavailable_try_again;
    case CX_ENOMEM: return std::errc::not_enough_memory;
    case CX_EACCES: return std::errc::permission_denied;
    case CX_EBUSY: return std::errc::device_or_resource_busy;
    case CX_EEXIST: return std::errc::file_exists;
    case CX_EXDEV: return std::errc::cross_device_link;
    case CX_ENODEV: return std::errc::no_such_device;
    case CX_ENOTDIR: return std::errc::not_a_directory;
    case CX_EISDIR: return std::errc::is_a_directory;
    case CX_EINVAL: return std::errc::invalid_argument;
    case CX_ENFILE: return std::errc::too_many_files_open_in_system;
    case CX_EMFILE: return std::errc::too_many_files_open;
    case CX_EFBIG: return std::errc::file_too_large;
    case CX_ENOSPC: return std::errc::no_space_on_device;
    case CX_ESPIPE: return std::errc::invalid_seek;
    case CX_EROFS: return std::errc::read_only_file_system;
    case CX_EMLINK: return std::errc::too_many_links;
    case CX_EPIPE: return std::errc::broken_pipe;
    case CX_EDOM: return std::errc::argument_out_of_domain;
    case CX_ERANGE: return std::errc::result_out_of_range;
    case CX_EDEADLK: return std::errc::resource_deadlock_would_occur;
    case CX_ENAMETOOLONG: return std::errc::filename_too_long;
    case CX_ENOLCK: return std::errc::no_lock_available;
    case CX_ENOSYS: return std::errc::function_not_supported;
    case CX_ENOTEMPTY: return std::errc::directory_not_empty;
    case CX_ELOOP: return std::errc::too_many_symbolic_link_levels;
    case CX_EOVERFLOW: return std::errc::value_too_large;
    case CX_EILSEQ: return std::errc::illegal_byte_sequence;
    case CX_ECANCELED: return std::errc::operation_canceled;
    default: known = false; return std::errc{};
    }
}
inline int native(int value) noexcept {
    constexpr int values[]{0,CX_EPERM,CX_ENOENT,CX_EINTR,CX_EIO,CX_EBADF,CX_EAGAIN,CX_ENOMEM,CX_EACCES,
        CX_EBUSY,CX_EEXIST,CX_EXDEV,CX_ENODEV,CX_ENOTDIR,CX_EISDIR,CX_EINVAL,CX_ENFILE,CX_EMFILE,
        CX_EFBIG,CX_ENOSPC,CX_ESPIPE,CX_EROFS,CX_EMLINK,CX_EPIPE,CX_EDOM,CX_ERANGE,CX_EDEADLK,
        CX_ENAMETOOLONG,CX_ENOLCK,CX_ENOSYS,CX_ENOTEMPTY,CX_ELOOP,CX_EOVERFLOW,CX_EILSEQ,CX_ECANCELED};
    for (int candidate : values) {
        bool known;
        if (static_cast<int>(generic(candidate, known)) == value && known) return candidate;
    }
    return -1;
}
class generic_category final : public std::error_category {
public:
    const char* name() const noexcept override { return "generic"; }
    std::string message(int value) const override { return cx_strerror(native(value)); }
};
class system_category final : public std::error_category {
public:
    const char* name() const noexcept override { return "cx"; }
    std::string message(int value) const override { return cx_strerror(value); }
    std::error_condition default_error_condition(int value) const noexcept override {
        bool known;
        auto condition = generic(value, known);
        return known ? std::make_error_condition(condition) : std::error_condition(value, *this);
    }
};
}
namespace std {
inline const error_category& generic_category() noexcept {
    static cx::detail::errors::generic_category instance;
    return instance;
}
inline const error_category& system_category() noexcept {
    static cx::detail::errors::system_category instance;
    return instance;
}

class system_error : public runtime_error {
    error_code code_;
    static string describe(error_code code, string_view prefix) {
        string text(prefix);
        if (!text.empty()) text.append(": ");
        text.append(code.message());
        return text;
    }
public:
    system_error(error_code code, const string& text) : runtime_error(describe(code,text)),code_(code) {}
    system_error(error_code code, const char* text) : runtime_error(describe(code,text)),code_(code) {}
    explicit system_error(error_code code) : runtime_error(code.message()),code_(code) {}
    system_error(int value, const error_category& category, const string& text) : system_error(error_code(value,category),text) {}
    system_error(int value, const error_category& category, const char* text) : system_error(error_code(value,category),text) {}
    system_error(int value, const error_category& category) : system_error(error_code(value,category)) {}
    const error_code& code() const noexcept { return code_; }
};
}
