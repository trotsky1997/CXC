// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx Native output uses the selected freestanding FILE runtime"
#endif
#include <cx/stdio.hpp>

namespace cx::native {
enum class OutputStatus : unsigned char { ok, invalid_input, io_error };
enum class StandardOutput : unsigned char { output, error };

// Concrete output-only, non-owning selected Native FILE writer.
// No std::ostream ABI, buffering, locale, input, formatting flags or string
// ownership. The caller keeps any borrowed FILE alive for this object's use.
class OutputStream {
    FILE* borrowed_;
    StandardOutput standard_;
    bool is_standard_;
    OutputStatus status_;
    FILE* file() const noexcept;
    OutputStream& decimal(unsigned long long,bool) noexcept;
    void fail(OutputStatus) noexcept;
public:
    static constexpr __SIZE_TYPE__ text_limit=1024*1024;
    explicit OutputStream(FILE* file) noexcept;
    // Standard identities are only constant configuration of the two
    // actual persistent streams, never runtime dynamic initialization.
    explicit consteval OutputStream(StandardOutput target) noexcept
        : borrowed_(nullptr),standard_(target),is_standard_(true),status_(OutputStatus::ok) {}
    OutputStream(const OutputStream&)=delete;
    OutputStream& operator=(const OutputStream&)=delete;
    [[nodiscard]] bool good() const noexcept;
    explicit operator bool() const noexcept;
    [[nodiscard]] OutputStatus status() const noexcept;
    // Exact byte count, including NUL. A null pointer is valid only for zero
    // bytes. Sticky failure stops later writes; flush never clears failure.
    OutputStream& write(const char*,__SIZE_TYPE__) noexcept;
    OutputStream& text(const char*) noexcept;
    OutputStream& character(char) noexcept;
    OutputStream& signed_decimal(long long) noexcept;
    OutputStream& unsigned_decimal(unsigned long long) noexcept;
    OutputStream& boolean(bool) noexcept;
    OutputStream& flush() noexcept;
};

// Persistent nonowning standard stream identities resolve the actual standard
// FILE on each operation (so restored/redirected fd changes are observed).
OutputStream& standard_output() noexcept;
OutputStream& standard_error() noexcept;
bool flush_standard_output() noexcept;
} // namespace cx::native
