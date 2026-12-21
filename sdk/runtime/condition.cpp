// SPDX-License-Identifier: Apache-2.0
#include "include/cx/condition_state.hpp"

extern "C" void cxcrt_wait32(const unsigned*, unsigned) noexcept;
extern "C" void cxcrt_wake32(const unsigned*, bool) noexcept;

namespace cx::detail
{
namespace
{
enum : unsigned { queued, sleeping, waking, complete };

// A timer can expire after a notification detached the node and the caller
// destroyed its condition variable. Keep the gate alive independently. A
// detached node has no owner, so a late timeout never touches a dead queue.
struct alignas(64) Gate { unsigned char busy; };
constinit Gate gates[32]{};

unsigned char& gate_for(const wait_queue& q)
{
	return gates[(reinterpret_cast<__UINTPTR_TYPE__>(&q) >> 4) % 32].busy;
}

// Protect only linked-list operations. Never hold this guard across a system
// call, user lock operation or predicate.
struct queue_guard
{
	unsigned char& busy;
	explicit queue_guard(unsigned char& gate) : busy(gate)
	{
		while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE))
			__builtin_ia32_pause();
	}
	~queue_guard() { __atomic_clear(&busy, __ATOMIC_RELEASE); }
};

bool cancel(wait_node& node) noexcept
{
	queue_guard guard(*node.gate);
	auto* q = node.owner;
	if (!q)
		return false;
	if (node.previous)
		node.previous->next = node.next;
	else
		q->first = node.next;
	if (node.next)
		node.next->previous = node.previous;
	else
		q->last = node.previous;
	if (!q->first)
		q->bound = nullptr;
	node.owner = nullptr;
	return true;
}

wait_node* detach(wait_queue& q, bool all) noexcept
{
	queue_guard guard(gate_for(q));
	auto* batch = q.first;
	if (batch && !all)
	{
		q.first = batch->next;
		if (q.first)
			q.first->previous = nullptr;
		batch->next = nullptr;
	}
	else
		q.first = nullptr;
	if (!q.first)
	{
		q.last = nullptr;
		q.bound = nullptr;
	}
	for (auto* node = batch; node; node = node->next)
		node->owner = nullptr;
	return batch;
}
}

bool enqueue(wait_queue& q, wait_node& node, const void* mutex) noexcept
{
	node.gate = &gate_for(q);
	queue_guard guard(*node.gate);
	if (q.first && q.bound != mutex)
		return false;
	q.bound = mutex;
	node.owner = &q;
	node.previous = q.last;
	if (q.last)
		q.last->next = &node;
	else
		q.first = &node;
	q.last = &node;
	return true;
}

void park(wait_node& node, wait_timer timer) noexcept
{
	// A notify between enqueue and unlock changes queued before we get
	// here. A notify racing the syscall changes the expected word.
	unsigned expected = queued;
	if (__atomic_compare_exchange_n(&node.phase, &expected, sleeping, false,
	                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
	{
		while (__atomic_load_n(&node.phase, __ATOMIC_ACQUIRE) == sleeping)
		{
			if (!timer.block)
				cxcrt_wait32(&node.phase, sleeping);
			else if (!timer.block(&node.phase, sleeping, timer.end))
			{
				if (cancel(node))
					return;
				break; // A notification already owns this node.
			}
		}
	}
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
