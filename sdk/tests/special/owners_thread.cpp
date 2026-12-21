// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <memory>
#include <thread>

struct Value
{
	int stamp;
	std::atomic<int>* deaths;
	explicit Value(int stamp, std::atomic<int>* deaths) : stamp(stamp), deaths(deaths) {}
	~Value() { ++*deaths; }
};
struct Test
{
	std::atomic<int> deaths{}, waiting{}, started{}, errors{};
	std::atomic<bool> go{};
	std::atomic<std::shared_ptr<Value>> slot;
	std::atomic<std::weak_ptr<Value>> observer;
	std::atomic<std::shared_ptr<int>> done;
	std::weak_ptr<Value> lifetime;
	void worker()
	{
		++waiting;
		slot.wait(nullptr);
		auto weak = observer.load();
		auto owner = weak.lock();
		if (!owner || owner->stamp != 42)
			++errors;
		++started;
		while (!go.load())
		{
		}
		for (int i = 0; i < 3000; ++i)
		{
			auto p = owner;
			if (!p || !p.owner_equal(weak) || p->stamp != 42)
				++errors;
			auto q = slot.load(std::memory_order_acquire);
			if (q && (q->stamp != 42 || !q.owner_equal(owner)))
				++errors;
			auto r = weak.lock();
			if (!r || r->stamp != 42)
				++errors;
		}
		owner.reset();
		for (int i = 0; i < 10000; ++i)
		{
			auto p = weak.lock();
			if (!p)
				break;
			if (p->stamp != 42)
				++errors;
		}
	}
};

int main()
{
	Test t;
	constexpr int jobs = 6;
	std::thread threads[jobs];
	for (auto& th : threads)
		th = std::thread(&Test::worker, &t);
	auto initial = std::make_shared<Value>(42, &t.deaths);
	t.lifetime = initial;
	t.observer.store(t.lifetime);
	while (t.waiting.load() != jobs)
	{
	}
	t.slot.store(initial);
	t.slot.notify_all();
	while (t.started.load() != jobs)
	{
	}
	t.go.store(true);
	auto expected = std::shared_ptr<Value>(initial, nullptr);
	// An aliased null and the original have the same owner, but must not
	// compare equivalent for compare_exchange.
	if (t.slot.compare_exchange_strong(expected, nullptr) || expected != initial)
		return 2;
	if (!t.slot.compare_exchange_strong(expected, nullptr))
		return 2;
	initial.reset();
	expected.reset();
	for (auto& th : threads)
		th.join();
	if (t.deaths.load() != 1 || t.errors.load() || !t.lifetime.expired() || t.observer.load().lock())
		return 3;
	auto empty = std::weak_ptr<Value>{};
	auto expired = t.observer.exchange(empty);
	if (!expired.expired() || expired.owner_equal(empty))
		return 3;
	t.observer.wait(expired);
	bool callback = false;
	// A deleter may re-enter the same atomic. If invoked under its lock the
	// test would hang. The harness also enforces a wall-clock limit.
	t.done.store(std::shared_ptr<int>(nullptr, [&](int*) { callback = t.done.load().use_count() == 0; }));
	t.done.store(nullptr);
	if (!callback)
		return 3;
	// Conversely identical addresses alone do not establish equivalence.
	int value = 0;
	auto p = std::shared_ptr<int>(&value, [](int*) {});
	auto q = std::shared_ptr<int>(&value, [](int*) {});
	t.done.store(p);
	if (t.done.compare_exchange_weak(q, nullptr) || !q.owner_equal(p))
		return 3;
	t.done.notify_one();
	return 0;
}
