#include "include/cx/uchar.hpp"
#include "include/cx/errno.hpp"
// SPDX-License-Identifier: Apache-2.0
#include "cx/utf16_multibyte.hpp"
#include "cx/utf32.hpp"
#include "cx/utf8_stream.hpp"

namespace {
using usize = __SIZE_TYPE__;

constexpr usize kInvalid = static_cast<usize>(-1);
constexpr usize kIncomplete = static_cast<usize>(-2);
constexpr usize kSurrogate = static_cast<usize>(-3);

constexpr bool is_high_surrogate(unsigned unit) noexcept {
	return unit >= 0xD800u && unit <= 0xDBFFu;
}

constexpr bool is_low_surrogate(unsigned unit) noexcept {
	return unit >= 0xDC00u && unit <= 0xDFFFu;
}

bool is_valid_utf8_pending(const cx_utf16_mbstate* ps) noexcept {
	if (ps->count == 0 && ps->expected == 0) return true;
	if (ps->count == 0 || ps->expected < 2 || ps->expected > 4 ||
	    ps->count >= ps->expected) {
		return false;
	}
	const unsigned char lead = ps->pending[0];
	if (ps->expected == 2 && (lead < 0xC2u || lead > 0xDFu)) return false;
	if (ps->expected == 3 && (lead < 0xE0u || lead > 0xEFu)) return false;
	if (ps->expected == 4 && (lead < 0xF0u || lead > 0xF4u)) return false;
	for (unsigned i = 1; i < ps->count; ++i) {
		if ((ps->pending[i] & 0xC0u) != 0x80u) return false;
	}
	return true;
}

cx_utf8_stream_state to_stream_state(const cx_utf16_mbstate* ps) noexcept {
	cx_utf8_stream_state stream;
	cx_utf8_stream_reset(&stream);
	for (unsigned i = 0; i < 4; ++i) stream.pending[i] = ps->pending[i];
	stream.count = ps->count;
	stream.expected = ps->expected;
	return stream;
}

void store_stream_state(cx_utf16_mbstate* ps,
                        const cx_utf8_stream_state& stream) noexcept {
	for (unsigned i = 0; i < 4; ++i) ps->pending[i] = stream.pending[i];
	ps->count = stream.count;
	ps->expected = stream.expected;
}

cx_utf16_mbstate* select_mbr_state(cx_utf16_mbstate* ps) noexcept {
	static thread_local cx_utf16_mbstate fallback{};
	return ps ? ps : &fallback;
}

cx_utf16_mbstate* select_c16_state(cx_utf16_mbstate* ps) noexcept {
	static thread_local cx_utf16_mbstate fallback{};
	return ps ? ps : &fallback;
}

template<class CodeUnit>
usize mbrtoc16_impl(CodeUnit* pc16, const char* s, usize n,
                    cx_utf16_mbstate* ps) noexcept {
	ps = select_mbr_state(ps);
	if (s == nullptr) {
		pc16 = nullptr;
		s = "";
		n = 1;
	}
	if (ps->surrogate != 0) {
		if (ps->count != 0 || ps->expected != 0 || !is_low_surrogate(ps->surrogate))
			return kInvalid;
		if (pc16 != nullptr) *pc16 = static_cast<CodeUnit>(ps->surrogate);
		ps->surrogate = 0;
		return kSurrogate;
	}
	if (!is_valid_utf8_pending(ps)) return kInvalid;
	if (n == 0) return kIncomplete;

	// Feed one byte at a time so cx_utf8_stream_feed never buffers bytes past
	// the scalar completed by this call.
	cx_utf8_stream_state stream = to_stream_state(ps);
	for (usize i = 0; i < n; ++i) {
		unsigned scalar = 0;
		const cx_utf8_stream_result step =
			cx_utf8_stream_feed(&stream, s + i, 1, &scalar, 1);
		if (step.status == CX_UTF8_STREAM_INVALID_INPUT ||
		    step.status == CX_UTF8_STREAM_OUTPUT_TOO_SMALL) {
			return kInvalid;
		}
		if (step.status == CX_UTF8_STREAM_OK && step.written == 1) {
			store_stream_state(ps, stream);
			if (scalar == 0) {
				if (pc16 != nullptr) *pc16 = static_cast<CodeUnit>(0);
				return 0;
			}
			if (scalar <= 0xFFFFu) {
				if (pc16 != nullptr) *pc16 = static_cast<CodeUnit>(scalar);
				return i + 1;
			}
			const unsigned adjusted = scalar - 0x10000u;
			const unsigned high = 0xD800u + (adjusted >> 10);
			const unsigned low = 0xDC00u + (adjusted & 0x3FFu);
			if (pc16 != nullptr) *pc16 = static_cast<CodeUnit>(high);
			ps->surrogate = static_cast<unsigned short>(low);
			return i + 1;
		}
		if (step.status != CX_UTF8_STREAM_NEED_MORE &&
		    step.status != CX_UTF8_STREAM_OK) {
			return kInvalid;
		}
	}
	store_stream_state(ps, stream);
	return kIncomplete;
}

template<class CodeUnit>
usize c16rtomb_impl(char* s, CodeUnit c16, cx_utf16_mbstate* ps) noexcept {
	ps = select_c16_state(ps);
	char scratch[4];
	if (s == nullptr) {
		s = scratch;
		c16 = static_cast<CodeUnit>(0);
	}
	if (ps->count != 0 || ps->expected != 0) return kInvalid;

	const unsigned unit = static_cast<unsigned>(c16);
	unsigned scalar = 0;
	if (ps->surrogate != 0) {
		if (!is_high_surrogate(ps->surrogate) || !is_low_surrogate(unit))
			return kInvalid;
		scalar = 0x10000u +
		         ((static_cast<unsigned>(ps->surrogate) - 0xD800u) << 10) +
		         (unit - 0xDC00u);
		ps->surrogate = 0;
	} else {
		if (is_high_surrogate(unit)) {
			ps->surrogate = static_cast<unsigned short>(unit);
			return 0;
		}
		if (is_low_surrogate(unit)) return kInvalid;
		scalar = unit;
	}

	const cx_utf_result res = cx_utf32_to_utf8(&scalar, 1, s, 4);
	if (res.status != CX_UTF_OK) return kInvalid;
	return res.written;
}
}  // namespace

extern "C" void cx_utf16_mbstate_reset(cx_utf16_mbstate* state) noexcept {
	if (!state) return;
	for (unsigned i = 0; i < 4; ++i) state->pending[i] = 0;
	state->count = 0;
	state->expected = 0;
	state->surrogate = 0;
}

extern "C" bool cx_utf16_mbstate_is_initial(const cx_utf16_mbstate* state) noexcept {
	if (!state) return false;
	if (state->surrogate != 0 || state->count != 0 || state->expected != 0)
		return false;
	const cx_utf8_stream_state stream = to_stream_state(state);
	return cx_utf8_stream_finish(&stream).status == CX_UTF8_STREAM_OK;
}

extern "C" usize cx_mbrtoc16(unsigned short* pc16, const char* s, usize n,
                             cx_utf16_mbstate* ps) noexcept {
	return mbrtoc16_impl(pc16, s, n, ps);
}

extern "C" usize cx_c16rtomb(char* s, unsigned short c16,
                             cx_utf16_mbstate* ps) noexcept {
	return c16rtomb_impl(s, c16, ps);
}

namespace cx::text {
usize mbrtoc16(char16_t* pc16, const char* s, usize n,
               utf16_mbstate* ps) noexcept {
	return mbrtoc16_impl(pc16, s, n, ps);
}

usize c16rtomb(char* s, char16_t c16, utf16_mbstate* ps) noexcept {
	return c16rtomb_impl(s, c16, ps);
}
}  // namespace cx::text

extern "C" __SIZE_TYPE__ mbrtoc16(char16_t* out,const char* source,__SIZE_TYPE__ size,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    auto result=cx::text::mbrtoc16(out,source,size,state);
    if(result==static_cast<__SIZE_TYPE__>(-1)) {cx_utf16_mbstate_reset(state);*cx_errno_location()=CX_EILSEQ;}
    return result;
}
extern "C" __SIZE_TYPE__ c16rtomb(char* out,char16_t value,mbstate_t* state) noexcept {
    static thread_local mbstate_t internal{};
    if(!state)state=&internal;
    auto result=cx::text::c16rtomb(out,value,state);
    if(result==static_cast<__SIZE_TYPE__>(-1)) {cx_utf16_mbstate_reset(state);*cx_errno_location()=CX_EILSEQ;}
    return result;
}
