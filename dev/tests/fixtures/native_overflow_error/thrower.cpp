// SPDX-License-Identifier: Apache-2.0
#include "bridge.hpp"
#include <limits>
void throw_overflow(const std::string& text){throw std::overflow_error(text);}
std::size_t checked_mapped_add(std::size_t a,std::size_t b){
    // Exact original formatter map_offset checked addition and message.
    if (b > (std::numeric_limits<std::size_t>::max)() - a)
        throw std::overflow_error("CXFMT mapped byte offset is not representable");
    return a+b;
}
