#pragma once

#include <cstdint>

// Bytes of stack between `base` (an address recorded higher in the same
// thread's call chain) and `here`. Both arguments are addresses: no bytes
// of the stack markers are read.
inline std::uintptr_t stack_bytes_used(std::uintptr_t base, std::uintptr_t here)
{
	return base > here ? base - here : here - base;
}
