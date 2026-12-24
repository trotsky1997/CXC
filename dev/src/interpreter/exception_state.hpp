// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "memory.hpp"
#include <memory>

namespace cxc::interpret {

// The dynamic form of machine/exception_regions: a landing record stays
// installed while its cleanup runs. An exception read retires an active try,
// whereas a targetless cleanup converts it into an explicit cleanup record.
class ExceptionRegions {
    struct Region { lowir::BlockId landing; bool cleanup; bool active = false; };
    std::vector<Region> regions_;
public:
    void push(lowir::BlockId landing, bool cleanup) { regions_.push_back({landing, cleanup}); }
    void cleanup_clause();
    void exception_read();
    Result<bool> end();
    std::optional<lowir::BlockId> dispatch();
};

struct ExceptionObject {
    Address object;
    lowir::SymbolId type = lowir::kNoId;
    lowir::SymbolId destructor = lowir::kNoId;
    std::size_t handlers = 0;
    bool propagating = false;
    bool released = false;
    Error origin;
    // The current handler's view; ownership and destructor invocation always
    // use object, including after a base-reference catch and a rethrow.
    Address catch_object{};
};

// All exception payloads are interpreter allocations, never host C++ exception
// objects. Shared ownership keeps a landing's token valid across nested catches;
// language lifetime is governed by handlers/propagating, not use_count().
class ExceptionStorage {
    Memory& memory_;
    std::vector<std::shared_ptr<ExceptionObject>> objects_;
    std::vector<std::shared_ptr<ExceptionObject>> catches_;
    std::shared_ptr<ExceptionObject> pending_;
public:
    explicit ExceptionStorage(Memory& memory) : memory_(memory) {}
    ~ExceptionStorage() { clear(); }
    Result<Address> allocate(std::size_t bytes);
    Result<bool> start(Address, lowir::SymbolId type, lowir::SymbolId destructor);
    Result<std::shared_ptr<ExceptionObject>> begin_catch(Address);
    Result<std::shared_ptr<ExceptionObject>> end_catch();
    Result<bool> rethrow();
    Result<bool> resume(const std::shared_ptr<ExceptionObject>&);
    Result<bool> free_unthrown(Address);
    void release(std::shared_ptr<ExceptionObject>);
    void clear() noexcept;
    const std::shared_ptr<ExceptionObject>& pending() const noexcept { return pending_; }
};
} // namespace cxc::interpret
