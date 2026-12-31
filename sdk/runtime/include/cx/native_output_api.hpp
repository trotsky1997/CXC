// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx Native output uses the selected freestanding FILE runtime"
#endif
namespace cx::native {
// No layout or ownership exposed to an output-only client. These are
// synchronous operations on an existing live stream borrowed from its
// owner; the provider keeps the same sticky status and FILE identity.
class OutputStream;
OutputStream& standard_output() noexcept;
OutputStream& standard_error() noexcept;
bool flush_standard_output() noexcept;
bool output_good(const OutputStream&) noexcept;
bool output_write(OutputStream&,const char*,__SIZE_TYPE__) noexcept;
bool output_text(OutputStream&,const char*) noexcept;
bool output_signed_decimal(OutputStream&,long long) noexcept;
bool output_unsigned_decimal(OutputStream&,unsigned long long) noexcept;
bool output_flush(OutputStream&) noexcept;
}
