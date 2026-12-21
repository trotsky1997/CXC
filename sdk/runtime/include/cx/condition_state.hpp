// SPDX-License-Identifier: Apache-2.0
#pragma once

// Shared by the freestanding C++ headers and libcxlibcpp, which is itself
// compiled with -nostdinc. A node lives in the waiting call's stack frame.
namespace cx::detail
{
struct wait_node
{
	wait_node* next = nullptr;
	unsigned phase = 0;
};

struct wait_queue
{
	wait_node* first = nullptr;
	wait_node* last = nullptr;
	const void* bound = nullptr;
	unsigned char busy = 0;
};

bool enqueue(wait_queue&, wait_node&, const void*) noexcept;
void park(wait_node&) noexcept;
void notify(wait_queue&, bool all) noexcept;
}

extern "C" void cxcabi_after_tls(void (*)(void*, void*) noexcept, void*, void*) noexcept;
