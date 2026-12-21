// SPDX-License-Identifier: Apache-2.0
#include "include/cx/condition_state.hpp"

extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;

namespace cx::detail
{
namespace
{
enum : unsigned { queued, sleeping, waking, complete };

// Protect only linked-list operations. Never hold this guard across a system
// call, user lock operation or predicate.
struct queue_guard
{
	wait_queue& queue;
	explicit queue_guard(wait_queue& q) : queue(q)
	{
		while (__atomic_test_and_set(&q.busy, __ATOMIC_ACQUIRE))
			__builtin_ia32_pause();
	}
	~queue_guard() { __atomic_clear(&queue.busy, __ATOMIC_RELEASE); }
};

wait_node* detach(wait_queue& q, bool all) noexcept
{
	queue_guard guard(q);
	auto* batch = q.first;
	if (batch && !all)
	{
		q.first = batch->next;
		batch->next = nullptr;
	}
	else
		q.first = nullptr;
	if (!q.first)
	{
		q.last = nullptr;
		q.bound = nullptr;
	}
	return batch;
}
}

bool enqueue(wait_queue& q, wait_node& node, const void* mutex) noexcept
{
	queue_guard guard(q);
	if (q.first && q.bound != mutex)
		return false;
	q.bound = mutex;
	if (q.last)
		q.last->next = &node;
	else
		q.first = &node;
	q.last = &node;
	return true;
}

void park(wait_node& node) noexcept
{
	// A notify between enqueue and unlock changes queued before we get
	// here. A notify racing the syscall changes the expected word.
	unsigned expected = queued;
	if (__atomic_compare_exchange_n(&node.phase, &expected, sleeping, false,
	                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
		while (__atomic_load_n(&node.phase, __ATOMIC_ACQUIRE) == sleeping)
			cxcrt_wait32(&node.phase, sleeping);
	// Even a spurious OS wake must not reclaim the node while the notifier
	// still has its address. The final store hands back the stack slot.
	while (__atomic_load_n(&node.phase, __ATOMIC_ACQUIRE) != complete)
		__builtin_ia32_pause();
}

void notify(wait_queue& q, bool all) noexcept
{
	// Detach a snapshot. Later arrivals cannot consume this notification.
	// No further access to the condition variable is needed while awakened
	// callers are reacquiring their external locks.
	auto* node = detach(q, all);
	while (node)
	{
		auto* next = node->next;
		if (__atomic_exchange_n(&node->phase, waking, __ATOMIC_ACQ_REL) == sleeping)
			cxcrt_wake32(&node->phase, false);
		__atomic_store_n(&node->phase, complete, __ATOMIC_RELEASE);
		node = next;
	}
}
}
