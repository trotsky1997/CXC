// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native code-unit strings require -ffreestanding"
#endif
#include <cx/native_stdexcept_abi.hpp>

// Selected contiguous path strings. A code unit is stored at its original
// width. Character encoding and validation belong to the path conversion
// routines. In particular a wide element on Linux need not be a UTF-16 unit.
namespace std {
template<class Char>
class basic_string<Char, char_traits<Char>, allocator<Char>> {
    static_assert(cx::rt::is_same<Char,wchar_t>::value || cx::rt::is_same<Char,char16_t>::value ||
                  cx::rt::is_same<Char,char32_t>::value
#if __cplusplus >= 202002L
                  || cx::rt::is_same<Char,char8_t>::value
#endif
                  , "unsupported selected string code unit");
public:
    using value_type = Char;
    using traits_type = char_traits<Char>;
    using allocator_type = allocator<Char>;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using iterator = Char*;
    using const_iterator = const Char*;
    using reference = Char&;
    using const_reference = const Char&;
    static constexpr size_type npos = static_cast<size_type>(-1);
private:
    Char* ptr_ = nullptr;
    size_t size_ = 0;
    size_t capacity_ = 0;
    Char zero_{};

    [[noreturn]] static void length_failure() {
#if defined(__cpp_exceptions)
        throw length_error("selected code-unit string too long");
#else
        __builtin_trap();
#endif
    }
    void release() noexcept {
        if (ptr_) allocator_type().deallocate(ptr_, capacity_ + 1);
    }
    void take(basic_string& other) noexcept {
        ptr_ = other.ptr_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.ptr_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }
    template<class Source> void initialize(const Source* p, size_t count) {
        if (!count) return;
        reserve(count);
        for (size_t i = 0; i < count; ++i) ptr_[i] = static_cast<Char>(p[i]);
        ptr_[count] = Char{};
        size_ = count;
    }
public:
    basic_string() noexcept = default;
    basic_string(const Char* p, size_t n) { initialize(p, n); }
    basic_string(const Char* p) : basic_string(p, traits_type::length(p)) {}
    basic_string(size_t count, Char c) { resize(count, c); }
    template<class Source> requires (__is_integral(Source))
    basic_string(const Source* first, const Source* last) {
        initialize(first, first == last ? 0 : static_cast<size_t>(last - first));
    }
    basic_string(const basic_string& other) : basic_string(other.data(), other.size()) {}
    basic_string(basic_string&& other) noexcept { take(other); }
    ~basic_string() { release(); }
    basic_string& operator=(basic_string&& other) noexcept {
        if (this != &other) {
            release();
            take(other);
        }
        return *this;
    }
    basic_string& operator=(const basic_string& other) {
        if (this != &other) *this = basic_string(other);
        return *this;
    }
    basic_string& operator=(const Char* p) { return *this = basic_string(p); }
    operator basic_string_view<Char>() const noexcept { return {data(), size_}; }
    size_t size() const noexcept { return size_; }
    size_t length() const noexcept { return size_; }
    size_t capacity() const noexcept { return capacity_; }
    size_t max_size() const noexcept { return static_cast<size_t>(__PTRDIFF_MAX__) / sizeof(Char) - 1; }
    bool empty() const noexcept { return size_ == 0; }
    const Char* c_str() const noexcept { return data(); }
    Char* data() noexcept { return ptr_ ? ptr_ : &zero_; }
    const Char* data() const noexcept { return ptr_ ? ptr_ : &zero_; }
    iterator begin() noexcept { return data(); }
    const_iterator begin() const noexcept { return data(); }
    iterator end() noexcept { return data() + size_; }
    const_iterator end() const noexcept { return data() + size_; }
    Char& operator[](size_t i) noexcept { return data()[i]; }
    const Char& operator[](size_t i) const noexcept { return data()[i]; }
#if __cplusplus >= 202002L
    bool starts_with(Char ch) const noexcept { return size_ && traits_type::eq(data()[0], ch); }
    bool starts_with(const Char* prefix) const {
        const auto n = traits_type::length(prefix);
        return n <= size_ && !traits_type::compare(data(), prefix, n);
    }
    bool starts_with(basic_string_view<Char> prefix) const noexcept {
        return basic_string_view<Char>(data(), size_).starts_with(prefix);
    }
    bool ends_with(Char ch) const noexcept { return size_ && traits_type::eq(data()[size_ - 1], ch); }
    bool ends_with(const Char* suffix) const {
        const auto n = traits_type::length(suffix);
        return n <= size_ && !traits_type::compare(data() + size_ - n, suffix, n);
    }
    bool ends_with(basic_string_view<Char> suffix) const noexcept {
        return basic_string_view<Char>(data(), size_).ends_with(suffix);
    }
#endif
    void clear() noexcept { size_ = 0; data()[0] = Char{}; }
    void reserve(size_t count) {
        if (count <= capacity_) return;
        if (count > max_size()) length_failure();
        Char* next = allocator_type().allocate(count + 1);
        for (size_t i = 0; i <= size_; ++i) next[i] = data()[i];
        release();
        ptr_ = next;
        capacity_ = count;
    }
    void resize(size_t count, Char c = Char{}) {
        reserve(count);
        while (size_ < count) ptr_[size_++] = c;
        size_ = count;
        data()[count] = Char{};
    }
    void push_back(Char c) {
        if (size_ == capacity_) {
            if (size_ == max_size()) length_failure();
            reserve(size_ > max_size() / 2 ? max_size() : size_ ? 2 * size_ : 1);
        }
        ptr_[size_++] = c;
        ptr_[size_] = Char{};
    }
    friend bool operator==(const basic_string& a, const basic_string& b) noexcept {
        return a.size() == b.size() && !traits_type::compare(a.data(), b.data(), a.size());
    }
    friend bool operator==(const basic_string& a, const Char* b) noexcept {
        return a.size() == traits_type::length(b) && !traits_type::compare(a.data(), b, a.size());
    }
};

using wstring = basic_string<wchar_t>;
using u16string = basic_string<char16_t>;
using u32string = basic_string<char32_t>;
#if __cplusplus >= 202002L
using u8string = basic_string<char8_t>;
#endif
}
