// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <memory>
#include <thread>
#include <utility>

struct Prefix { int tag = 17; };
struct Record { int value = 42; };
struct Item : Prefix, Record {
    std::weak_ptr<Item> self;
    int* count;
    explicit Item(int& destroyed) : count(&destroyed) {}
    ~Item() {
        if (!self.expired() || self.lock()) __builtin_trap();
        ++*count;
    }
};

int sequential() {
    int destroyed = 0;
    std::weak_ptr<Item> empty;
    if (!empty.expired() || empty.use_count() || empty.lock()) return 1;
    auto owner = std::make_shared<Item>(destroyed);
    owner->self = owner;
    std::weak_ptr<Item> view(owner);
    std::weak_ptr<const Record> base(view);
    if (view.use_count() != 1 || base.expired()) return 2;
    const Record* adjusted = owner.get();
    if (static_cast<const void*>(adjusted) == static_cast<const void*>(owner.get())) return 3;
    auto borrowed = base.lock();
    if (borrowed.get() != adjusted || borrowed->value != 42 || owner.use_count() != 2) return 4;
    empty = std::move(view);
    if (!view.expired() || empty.expired()) return 5;
    owner.reset();
    if (empty.use_count() != 1 || destroyed) return 6;
    borrowed.reset();
    if (destroyed != 1 || !empty.expired() || empty.lock() || base.lock()) return 7;
    std::weak_ptr<Record> converted(empty);
    if (!converted.expired() || converted.lock()) return 8;
    empty.reset();
    base.reset();
    converted.reset();
    // The last explicit weak reference is a member of the target.
    owner = std::make_shared<Item>(destroyed);
    owner->self = owner;
    owner.reset();
    if (destroyed != 2) return 9;
    owner = std::make_shared<Item>(destroyed);
    std::shared_ptr<void> erased = owner;
    std::weak_ptr<const void> observed = erased;
    std::shared_ptr<int> member(owner, &owner->value);
    auto copy = std::static_pointer_cast<Item>(erased);
    auto moved = std::static_pointer_cast<Item>(std::move(erased));
    if (erased || moved.get() != owner.get() || owner.use_count() != 4 || copy != owner) return 12;
    owner.reset();
    copy.reset();
    moved.reset();
    if (destroyed != 2 || *member != 42 || observed.use_count() != 1) return 13;
    member.reset();
    if (destroyed != 3 || !observed.expired()) return 14;
    std::shared_ptr<const Item> external(new Item(destroyed));
    std::weak_ptr<const Item> waiting(external);
    std::shared_ptr<const Record> projected = external;
    external.reset();
    if (destroyed != 3 || !waiting.lock() || projected->value != 42) return 15;
    projected.reset(new Item(destroyed));
    if (destroyed != 4 || !waiting.expired() || waiting.lock()) return 16;
    projected.reset();
    if (destroyed != 5) return 17;
    // A typed null pointer has a control group. nullptr alone has none.
    std::shared_ptr<int> typed_null(static_cast<int*>(nullptr));
    if (typed_null || typed_null.use_count() != 1) return 18;
    return 0;
}

struct Gate {
    std::atomic<int> state{0};
    std::atomic<int> destroyed{0};
};
struct Slow {
    Gate* gate;
    int value = 42;
    explicit Slow(Gate& g) : gate(&g) {}
    ~Slow() {
        gate->state.store(3);
        while (gate->state.load() != 4) std::this_thread::yield();
        gate->destroyed.fetch_add(1);
    }
};

int main() {
    if (int code = sequential()) return code;
    Gate gate;
    auto owner = std::make_shared<Slow>(gate);
    std::weak_ptr<Slow> first(owner);
    auto last = first;
    int worker = 0;
    std::thread releaser([&] {
        auto hold = first.lock();
        if (!hold || hold->value != 42) __builtin_trap();
        gate.state.store(1);
        while (gate.state.load() != 2) std::this_thread::yield();
        if (hold.use_count() != 1) worker = 10;
        hold.reset();
    });
    while (gate.state.load() != 1) std::this_thread::yield();
    owner.reset();
    if (last.expired() || last.use_count() != 1 || gate.destroyed.load()) __builtin_trap();
    gate.state.store(2);
    while (gate.state.load() != 3) std::this_thread::yield();
    // The last owner has already decremented the strong count to zero.
    // A lock during destruction must fail. Releasing both observers must
    // leave the block alive until the worker completes destruction.
    if (!last.expired() || last.lock() || first.lock() || gate.destroyed.load()) __builtin_trap();
    first.reset();
    last.reset();
    gate.state.store(4);
    releaser.join();
    if (worker) return worker;
    if (gate.destroyed.load() != 1) return 11;
    return 42;
}
