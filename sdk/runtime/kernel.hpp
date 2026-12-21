// SPDX-License-Identifier: Apache-2.0
#pragma once
// Linux x86-64 raw syscall ABI. Negative return values hold -errno.
namespace
{
inline long kernel(long nr, long a = 0, long b = 0, long c = 0, long d = 0, long e = 0, long f = 0) noexcept
{
	register long r10 asm("r10") = d;
	register long r8 asm("r8") = e;
	register long r9 asm("r9") = f;
	long value;
	asm volatile("syscall" : "=a"(value) : "a"(nr), "D"(a), "S"(b), "d"(c),
	             "r"(r10), "r"(r8), "r"(r9) : "rcx", "r11", "cc", "memory");
	return value;
}
}
