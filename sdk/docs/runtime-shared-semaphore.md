# Shared/timed ownership and semaphore waits

This functionality batch extends the self-owned freestanding synchronization headers. The existing latch and barrier are retained; the new work supplies the missing shared_mutex standard overlay, shared_timed_mutex, timed lock ownership wrappers and complete semaphore waiting entrypoints.

## Shared and timed mutexes

`sdk/runtime/include/cx/shared_mutex.hpp` supplies shared_mutex, shared_timed_mutex and shared_lock. Their internal state uses the existing self-owned mutex and wait_queue implementation. Shared_mutex is now independently consumable through `<shared_mutex>` rather than relying on a later include to define its condition waiting dependency.

Shared ownership admits multiple readers and excludes a writer. A waiting writer closes admission to new readers. The last reader or exclusive unlock wakes waiters. Reader saturation waits for capacity rather than overflowing its count. This is reader-admission writer preference, not a FIFO or starvation-free scheduling guarantee.

Plain try_lock/try_lock_shared use a nonblocking attempt on the internal gate and never enter the wait queue. Zero/negative relative timeouts and expired absolute timeouts use an immediate try. Shared_timed_mutex supplies try_lock_for/until and try_lock_shared_for/until with the ordinary [shared timed mutex interface](https://en.cppreference.com/cpp/thread/shared_timed_mutex).

Relative waits create one saturating monotonic deadline before waiting, so notifications and early native returns do not restart the duration. Until waits reuse the existing clock-aware helpers and reevaluate the caller's clock on wake/timeout. Scheduling and resource contention may extend wall-clock return time; arbitrary clock changes are observed when the helper reevaluates that clock.

Each blocking/timed writer uses a scoped arrival ticket. Success marks exclusive ownership before leaving the ticket; timeout/error removes the queued-writer count and notifies readers when no active writer prevents admission. This reopens reader admission even when an older reader still holds the mutex.

These are nonrecursive mutexes with no implicit upgrade/downgrade. The caller must follow ownership and synchronization-object lifetime requirements. Invalid detected unlock/RAII state terminates in this no-exception profile.

## Timed RAII ownership

Shared_lock now has duration/time-point constructors and try_lock_for/until. Unique_lock in cx/mutex.hpp has the corresponding exclusive constructors/methods, allowing shared_timed_mutex to be used by either standard ownership wrapper.

A timed failure leaves the wrapper associated with its mutex while owns_lock remains false. Move transfers association and ownership; moving into an owning shared_lock releases its old ownership first. Release returns the mutex pointer and transfers the responsibility to unlock to the caller. Destruction unlocks only when ownership is held.

## Counting and binary semaphores

`sdk/runtime/include/cx/semaphore.hpp` now uses an aligned unsigned native wait word with compiler atomic operations. It removes the previous ptrdiff_t-to-unsigned size assertion that rejected the supported x64 ABI. On the supported x64 targets, max() is the full unsigned 32-bit count; LeastMaxValue is checked against that implementation limit.

Acquire/try_acquire use acquire operations and release publishes prior writes through a release CAS. Release checks count overflow and accepts update zero as a no-op. Zero is permitted by the [standard release preconditions](https://en.cppreference.com/cpp/thread/counting_semaphore/release). A single permit wakes one waiter; multiple permits wake all contenders, which still atomically claim exactly the available permits.

Try_acquire_for uses one monotonic deadline and a final permit attempt at timeout. A nonpositive duration makes an immediate attempt and otherwise returns false without entering the timed native wait. Try_acquire_until recomputes the remaining clock interval after native returns. Existing permits may be acquired immediately even for an expired timeout.

Counter initialization and release increments are checked before narrowing to the wait-word type. The implementation does not reinterpret a std::atomic object as an unrelated raw unsigned layout.

## Existing native runtime path

All blocking remains on the existing runtime services:

- cxcrt_wait32/cxcrt_wake32 for untimed native word waits.
- cx::detail::timed_wait32/monotonic_ns in sdk/runtime/condition_time.cpp for timed waits.
- sdk/runtime/condition.cpp for stack wait-node enrollment, notification and parking.

The source already supplies Linux x86-64 futex/monotonic-clock and Windows x64 WaitOnAddress/performance-counter paths. No new external threading/CRT dependency or new platform implementation was introduced. Existing cxlibcpp package sources provide these services; no new runtime cpp member is needed.

## Standard headers and module

New overlay: sdk/libstdcxx/cxlib/shared_mutex. Updated semaphore overlay forwards hosted use through include_next and selects cx for the freestanding profile. cx/std.cppm exports shared_timed_mutex alongside the existing shared_mutex/shared_lock/counting_semaphore/binary_semaphore names.

## Source cases

Three new entries in sdk/tests/run.py:

- cxlib-shared-mutex-owned → shared_mutex_owned_unit.cpp
- cxlib-semaphore-owned → semaphore_owned_unit.cpp
- cxlib-shared-semaphore-module → runtime_shared_semaphore_module_unit.cpp

The sources cover simultaneous readers, writer exclusion, timed success/failure, moved/released RAII ownership, failed-writer reader-admission cleanup, release zero, maximum count initialization, immediate/relative/absolute timeout entrypoints, permit counts, release/acquire publication and multiple waiters. A module consumer combines timed unique/shared ownership, native threads and semaphore handoffs.

Only functionality and unit-test source was written. No compilation, program/test execution, cross-platform validation, hash work, cross-review, baseline or performance work was performed.
