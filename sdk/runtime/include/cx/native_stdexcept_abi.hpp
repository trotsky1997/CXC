// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native stdexcept requires -ffreestanding"
#endif
#include <cx/native_exception_base.hpp>
#include <cstddef>
#include <cx/native_string_fwd.hpp>

namespace cx::rt::native_exception_detail {
struct message_block;
// Real reference-counted immutable diagnostic text. Copy does not
// allocate; the selected ordinary Native provider owns the last release.
class message_owner {
    message_block* block_;
public:
    explicit message_owner(const char* text);
    message_owner(const char* text,std::size_t bytes);
    message_owner(const message_owner&) noexcept;
    message_owner& operator=(const message_owner&) noexcept;
    ~message_owner() noexcept;
    const char* what()const noexcept;
};
}

namespace std {
using string=basic_string<char,char_traits<char>,allocator<char>>;
// Finite C++23 runtime-only classes used by the actual compiler and
// bounded owning containers. No complete stdexcept/constexpr/exception_ptr.
class logic_error : public exception {
    cx::rt::native_exception_detail::message_owner message_;
    logic_error(const char*,std::size_t);
public:
    explicit logic_error(const char*);
    inline explicit logic_error(const string&);
    logic_error(const logic_error&) noexcept;
    logic_error& operator=(const logic_error&) noexcept;
    ~logic_error() noexcept override;
    const char* what()const noexcept override;
};
class runtime_error : public exception {
    cx::rt::native_exception_detail::message_owner message_;
    runtime_error(const char*,std::size_t);
public:
    explicit runtime_error(const char*);
    inline explicit runtime_error(const string&);
    runtime_error(const runtime_error&) noexcept;
    runtime_error& operator=(const runtime_error&) noexcept;
    ~runtime_error() noexcept override;
    const char* what()const noexcept override;
};
class length_error : public logic_error {
public:
    explicit length_error(const char*);
    inline explicit length_error(const string&);
    length_error(const length_error&) noexcept;
    length_error& operator=(const length_error&) noexcept;
    ~length_error() noexcept override;
};
class invalid_argument : public logic_error {
public:
    explicit invalid_argument(const char*);
    inline explicit invalid_argument(const string&);
    invalid_argument(const invalid_argument&) noexcept;
    invalid_argument& operator=(const invalid_argument&) noexcept;
    ~invalid_argument() noexcept override;
};
class out_of_range : public logic_error {
public:
    explicit out_of_range(const char*);
    inline explicit out_of_range(const string&);
    out_of_range(const out_of_range&) noexcept;
    out_of_range& operator=(const out_of_range&) noexcept;
    ~out_of_range() noexcept override;
};
class overflow_error : public runtime_error {
public:
    explicit overflow_error(const char*);
    inline explicit overflow_error(const string&);
    overflow_error(const overflow_error&) noexcept;
    overflow_error& operator=(const overflow_error&) noexcept;
    ~overflow_error() noexcept override;
};
}
