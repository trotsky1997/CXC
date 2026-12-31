// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_stdexcept_abi.hpp>
#include <string>

// The actual selected string is required only at the public adapter.
// The provider's complete identical class declarations are available
// without parsing or emitting unrelated string implementation bodies.
namespace std {
inline logic_error::logic_error(const string& text):logic_error(text.data(),text.size()) {}
inline runtime_error::runtime_error(const string& text):runtime_error(text.data(),text.size()) {}
inline length_error::length_error(const string& text):logic_error(text) {}
// The selected logic_error already owns its message and copies without allocation.
class domain_error : public logic_error {
public:
    explicit domain_error(const char* text) : logic_error(text) {}
    explicit domain_error(const string& text) : logic_error(text) {}
};
inline invalid_argument::invalid_argument(const string& text):logic_error(text) {}
inline out_of_range::out_of_range(const string& text):logic_error(text) {}
inline overflow_error::overflow_error(const string& text):runtime_error(text) {}
}
