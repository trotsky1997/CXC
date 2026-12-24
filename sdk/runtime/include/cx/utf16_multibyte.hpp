// SPDX-License-Identifier: Apache-2.0
#pragma once

// Public, target-independent, mbstate_t-compatible incremental conversion
// state for UTF-8 <-> UTF-16 (mbrtoc16 / c16rtomb). Zero-initialization
// represents the initial conversion state.
//
// Shared native mbstate_t layout (8 bytes):
// - pending[0..3], count, expected: pending incomplete UTF-8 scalar bytes
//   (mirrors cx_utf8_stream_state without target-dependent __SIZE_TYPE__).
// - surrogate: pending UTF-16 surrogate unit (0xDC00..0xDFFF low surrogate
//   waiting to be emitted by mbrtoc16, or 0xD800..0xDBFF high surrogate
//   buffered by c16rtomb; 0 when none).
#include "mbstate.hpp"
typedef mbstate_t cx_utf16_mbstate;

// Reset state to the initial conversion state (all zero).
extern "C" void cx_utf16_mbstate_reset(cx_utf16_mbstate* state) noexcept;

// Return true iff state represents the clean initial conversion state.
extern "C" bool cx_utf16_mbstate_is_initial(const cx_utf16_mbstate* state) noexcept;

// C11 mbrtoc16 semantics over UTF-8 using explicit cx_utf16_mbstate:
// - s == nullptr is equivalent to cx_mbrtoc16(nullptr, "", 1, ps).
// - Returns 0 if the decoded scalar is U+0000 (and writes 0 if pc16 != nullptr).
// - Returns 1..n for bytes consumed to complete a scalar (writes high surrogate
//   and stores low surrogate in ps->surrogate for supplementary scalars).
// - Returns static_cast<__SIZE_TYPE__>(-3) when emitting a stored low surrogate
//   (0 bytes of s consumed).
// - Returns static_cast<__SIZE_TYPE__>(-2) when n bytes are valid but incomplete
//   (or n == 0 with no stored surrogate).
// - Returns static_cast<__SIZE_TYPE__>(-1) on invalid UTF-8 or invalid state.
extern "C" __SIZE_TYPE__ cx_mbrtoc16(unsigned short* pc16, const char* s,
                                      __SIZE_TYPE__ n,
                                      cx_utf16_mbstate* ps) noexcept;

// C11 c16rtomb semantics over UTF-8 using explicit cx_utf16_mbstate:
// - s == nullptr is equivalent to cx_c16rtomb(internal_buf, 0, ps).
// - If c16 is a high surrogate (0xD800..0xDBFF) in initial state, buffers it
//   and returns 0.
// - If a high surrogate is buffered and c16 is a low surrogate (0xDC00..0xDFFF),
//   writes the 4-byte UTF-8 sequence to s, clears state, and returns 4.
// - If c16 is a BMP scalar (including 0) in initial state, writes 1..3 UTF-8
//   bytes to s and returns the byte count.
// - Returns static_cast<__SIZE_TYPE__>(-1) on unpaired surrogates or invalid state.
extern "C" __SIZE_TYPE__ cx_c16rtomb(char* s, unsigned short c16,
                                      cx_utf16_mbstate* ps) noexcept;

namespace cx::text {
using utf16_mbstate = cx_utf16_mbstate;

inline void utf16_mbstate_reset(utf16_mbstate* state) noexcept {
	cx_utf16_mbstate_reset(state);
}

inline bool utf16_mbstate_is_initial(const utf16_mbstate* state) noexcept {
	return cx_utf16_mbstate_is_initial(state);
}

// Typed C++ forms for char16_t storage without reinterpret_cast.
__SIZE_TYPE__ mbrtoc16(char16_t* pc16, const char* s, __SIZE_TYPE__ n,
                       utf16_mbstate* ps) noexcept;
__SIZE_TYPE__ c16rtomb(char* s, char16_t c16, utf16_mbstate* ps) noexcept;
}
