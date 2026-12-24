#pragma once

#include "memory.hpp"

namespace cxc::interpret {

// Implements C wcstok over interpreter memory. `state` is the address of a
// target-width pointer cell (wchar_t **); the returned and stored pointers are
// symbolic Memory addresses. `bytes` is the target wchar_t width.
Result<Address> wide_wcstok(Memory& memory, Address string, Address delimiters,
                            Address state, unsigned bytes);

} // namespace cxc::interpret
