// SPDX-License-Identifier: Apache-2.0
#include "cx/utf_scalar_stream.hpp"

namespace cx {
namespace {

struct Utf8Input {
    using unit = char;
    using state = utf8_to_utf16_state;
    static utf_stream_size pending(const state& value) noexcept {
        return cx_utf8_decode_pending(&value.decoder);
    }
    static utf_stream_status decode(state& candidate, const char* input,
            char32_t& scalar, utf_stream_size& consumed, utf_stream_size& produced) noexcept {
        const auto status = cx_utf8_to_char32_stream(&candidate.decoder, input, 1,
            &scalar, 1, &consumed, &produced, 0);
        if (status == CX_UTF8_OK) return utf_stream_status::ok;
        if (status == CX_UTF8_INVALID_SEQUENCE) return utf_stream_status::invalid_sequence;
        return utf_stream_status::invalid_argument;
    }
    static utf_stream_size output_size(char32_t scalar) noexcept {
        return cx_utf16_encoded_size(scalar);
    }
    static void write(char32_t scalar, char16_t* destination, utf_stream_size capacity,
            utf_stream_size& written) noexcept {
        cx_utf16_encode_scalar(scalar, destination, capacity, &written);
    }
};

struct Utf16Input {
    using unit = char16_t;
    using state = utf16_to_utf8_state;
    static utf_stream_size pending(const state& value) noexcept {
        return cx_utf16_decode_pending(&value.decoder);
    }
    static utf_stream_status decode(state& candidate, const char16_t* input,
            char32_t& scalar, utf_stream_size& consumed, utf_stream_size& produced) noexcept {
        const auto status = cx_utf16_to_char32_stream(&candidate.decoder, input, 1,
            &scalar, 1, &consumed, &produced, 0);
        if (status == CX_UTF16_OK) return utf_stream_status::ok;
        if (status == CX_UTF16_INVALID_SEQUENCE) return utf_stream_status::invalid_sequence;
        return utf_stream_status::invalid_argument;
    }
    static utf_stream_size output_size(char32_t scalar) noexcept {
        return cx_utf8_encoded_size(scalar);
    }
    static void write(char32_t scalar, char* destination, utf_stream_size capacity,
            utf_stream_size& written) noexcept {
        cx_utf8_encode_scalar(scalar, destination, capacity, &written);
    }
};

template<class Input, class Output>
utf_stream_result convert(typename Input::state& state, const typename Input::unit* source,
        utf_stream_size source_length, Output* destination, utf_stream_size destination_capacity,
        bool end_of_input) noexcept {
    utf_stream_result result{utf_stream_status::ok, 0, 0, 0};
    if ((!source && source_length) || (!destination && destination_capacity) ||
        source_length > static_cast<utf_stream_size>(-1) - state.input_offset ||
        Input::pending(state) > state.input_offset) {
        result.status = utf_stream_status::invalid_argument;
        return result;
    }
    while (result.consumed < source_length) {
        auto candidate = state;
        char32_t scalar{};
        utf_stream_size consumed = 0;
        utf_stream_size produced = 0;
        const auto status = Input::decode(candidate, source + result.consumed,
                                          scalar, consumed, produced);
        if (status != utf_stream_status::ok || consumed != 1) {
            result.status = status == utf_stream_status::ok ?
                utf_stream_status::invalid_argument : status;
            result.error_offset = state.input_offset;
            return result;
        }
        if (produced) {
            const auto required = Input::output_size(scalar);
            if (!required) {
                result.status = utf_stream_status::invalid_sequence;
                result.error_offset = state.input_offset;
                return result;
            }
            if (required > destination_capacity - result.written) {
                result.status = utf_stream_status::output_too_small;
                return result;
            }
            utf_stream_size written = 0;
            Input::write(scalar, destination + result.written,
                         destination_capacity - result.written, written);
            result.written += written;
        }
        ++candidate.input_offset;
        state = candidate;
        ++result.consumed;
    }
    if (end_of_input && Input::pending(state)) {
        result.status = utf_stream_status::invalid_sequence;
        result.error_offset = state.input_offset - Input::pending(state);
    }
    return result;
}

} // namespace

utf_stream_result utf8_to_utf16_stream(utf8_to_utf16_state& state,
    const char* src, utf_stream_size src_len, char16_t* dst,
    utf_stream_size dst_cap, bool end_of_input) noexcept {
    return convert<Utf8Input>(state, src, src_len, dst, dst_cap, end_of_input);
}

utf_stream_result utf16_to_utf8_stream(utf16_to_utf8_state& state,
    const char16_t* src, utf_stream_size src_len, char* dst,
    utf_stream_size dst_cap, bool end_of_input) noexcept {
    return convert<Utf16Input>(state, src, src_len, dst, dst_cap, end_of_input);
}

} // namespace cx
