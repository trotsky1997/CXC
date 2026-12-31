// SPDX-License-Identifier: Apache-2.0
#pragma once

// Shared by the freestanding C++ headers and libcxlibcpp, which is itself
// compiled with -nostdinc. A node lives in the waiting call's stack frame.
namespace cx::detail
{
struct wait_queue;
struct wait_node
{
	wait_node* next = nullptr;
	wait_node* previous = nullptr;
	wait_queue* owner = nullptr;
	unsigned char* gate = nullptr;
	unsigned phase = 0;
};

struct wait_queue
{
	wait_node* first = nullptr;
	wait_node* last = nullptr;
	const void* bound = nullptr;
};

using ticks = unsigned long long;
// An arithmetic limit, with no per-member address or archive export.
enum : ticks { max_time = 0x7fffffffffffffffULL };
struct wait_timer
{
	bool (*block)(const unsigned*, unsigned, ticks) noexcept = nullptr;
	ticks end = 0;
};

ticks monotonic_ns() noexcept;
bool timed_wait32(const unsigned*, unsigned, ticks) noexcept;
bool enqueue(wait_queue&, wait_node&, const void*) noexcept;
void park(wait_node&, wait_timer) noexcept;
void notify(wait_queue&, bool all) noexcept;
}

extern "C" void cxcabi_after_tls(void (*)(void*, void*) noexcept, void*, void*) noexcept;
