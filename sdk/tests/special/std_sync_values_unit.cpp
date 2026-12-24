// SPDX-License-Identifier: Apache-2.0
#include <cx/semaphore.hpp>
#include <cx/shared_mutex.hpp>
#include <cx/thread.hpp>
#include <cx/print.hpp>

namespace
{
int failures = 0;

void expect(bool condition, const char* message)
{
	if (!condition)
	{
		++failures;
		std::println(message);
	}
}

void test_semaphore()
{
	std::counting_semaphore<4> sem(2);
	expect(sem.try_acquire(), "semaphore: first initial token available");
	expect(sem.try_acquire(), "semaphore: second initial token available");
	expect(!sem.try_acquire(), "semaphore: empty semaphore rejects try_acquire");
	sem.release(2);
	expect(sem.try_acquire(), "semaphore: first released token available");
	expect(sem.try_acquire(), "semaphore: second released token available");
	expect(!sem.try_acquire(), "semaphore: released count was bounded");

	std::binary_semaphore binary(0);
	expect(!binary.try_acquire(), "binary semaphore starts empty");
	binary.release();
	expect(binary.try_acquire(), "binary semaphore acquires released token");
}

void test_shared_mutex()
{
	std::shared_mutex mutex;
	expect(mutex.try_lock_shared(), "shared_mutex grants first shared lock");
	expect(mutex.try_lock_shared(), "shared_mutex grants concurrent shared lock");
	expect(!mutex.try_lock(), "shared_mutex rejects exclusive lock while readers hold it");
	mutex.unlock_shared();
	mutex.unlock_shared();
	expect(mutex.try_lock(), "shared_mutex grants exclusive lock after readers leave");
	expect(!mutex.try_lock_shared(), "shared_mutex rejects shared lock while writer holds it");
	mutex.unlock();
	expect(mutex.try_lock_shared(), "shared_mutex can be shared again after writer leaves");
	mutex.unlock_shared();

	std::shared_mutex guarded;
	{
		std::shared_lock<std::shared_mutex> lock(guarded);
		expect(lock.owns_lock() && lock.mutex() == &guarded, "shared_lock constructor owns associated mutex");
	}
	expect(guarded.try_lock(), "shared_lock destructor releases shared ownership");
	guarded.unlock();

	{
		std::shared_lock<std::shared_mutex> deferred(guarded, std::defer_lock);
		expect(!deferred.owns_lock() && deferred.mutex() == &guarded, "deferred shared_lock records mutex without locking");
		expect(deferred.try_lock(), "deferred shared_lock try_lock succeeds on free mutex");
		deferred.unlock();
		expect(!deferred.owns_lock(), "shared_lock unlock clears ownership");
		deferred.lock();
		expect(deferred.owns_lock(), "shared_lock lock acquires after explicit unlock");
	}
	expect(guarded.try_lock(), "shared_lock scope releases reacquired ownership");
	guarded.unlock();

	{
		std::shared_lock<std::shared_mutex> source(guarded);
		std::shared_lock<std::shared_mutex> moved(std::move(source));
		expect(!source.owns_lock() && source.mutex() == nullptr, "shared_lock move clears source");
		expect(moved.owns_lock() && moved.mutex() == &guarded, "shared_lock move transfers ownership");
	}
	expect(guarded.try_lock(), "moved shared_lock releases ownership at destruction");
	guarded.unlock();

	{
		std::shared_lock<std::shared_mutex> acquired(guarded, std::try_to_lock);
		expect(acquired.owns_lock(), "try_to_lock shared_lock acquires free mutex");
		std::shared_lock<std::shared_mutex> recipient;
		recipient = std::move(acquired);
		expect(recipient.owns_lock() && !acquired.owns_lock(), "shared_lock move assignment transfers ownership");
	}
	expect(guarded.try_lock(), "move-assigned shared_lock releases ownership at destruction");
	guarded.unlock();

	{
		expect(guarded.try_lock_shared(), "shared_lock release setup acquires mutex");
		std::shared_lock<std::shared_mutex> adopted(guarded, std::adopt_lock);
		expect(adopted.owns_lock(), "adopt_lock shared_lock records ownership");
		expect(adopted.release() == &guarded, "shared_lock release returns associated mutex");
		expect(!adopted.owns_lock() && adopted.mutex() == nullptr, "shared_lock release disowns mutex");
		guarded.unlock_shared();
	}
	expect(guarded.try_lock(), "released shared_lock leaves caller responsible for unlock");
	guarded.unlock();
}

void test_worker_handoff()
{
	std::binary_semaphore ready(0);
	std::binary_semaphore proceed(0);
	int value = 0;
	std::thread worker([&] {
		ready.release();
		proceed.acquire();
		value = 42;
	});
	ready.acquire();
	expect(value == 0, "worker waits before changing shared value");
	proceed.release();
	worker.join();
	expect(value == 42, "joined worker completed controlled handoff");
}
}

int main()
{
	test_semaphore();
	test_shared_mutex();
	test_worker_handoff();
	if (failures == 0)
		std::println("sync value unit tests passed");
	return failures == 0 ? 0 : 1;
}
