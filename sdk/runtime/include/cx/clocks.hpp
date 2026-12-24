// SPDX-License-Identifier: Apache-2.0
#pragma once

// cxlib clock ABI. Values are unsigned nanoseconds: realtime uses the Unix
// epoch; monotonic is an opaque duration from an unspecified steady origin.
// Returns false on OS failure, invalid output pointer, or conversion overflow.
extern "C" bool cxcrt_realtime_ns(unsigned long long* out) noexcept;
extern "C" bool cxcrt_monotonic_ns(unsigned long long* out) noexcept;
