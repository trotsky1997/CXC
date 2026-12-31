// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <utility>

// Shared genuine ordered fold; caller supplies a valid input range.
namespace std {
template<class InputIt, class T>
constexpr T accumulate(InputIt first, InputIt last, T init) {
    for (; first != last; ++first) init = std::move(init) + *first;
    return init;
}
template<class InputIt, class T, class BinaryOperation>
constexpr T accumulate(InputIt first, InputIt last, T init, BinaryOperation op) {
    for (; first != last; ++first) init = op(std::move(init), *first);
    return init;
}

}
