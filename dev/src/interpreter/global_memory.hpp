#pragma once
#include "memory.hpp"
#include <unordered_map>

namespace cxc { namespace interpret {

// Owns the interpreter allocations for supported defined globals. The
// Program must outlive this object because initializer data is read at create.
class Globals {
    Memory& memory_;
    std::unordered_map<lowir::SymbolId, Address> addresses_;
    std::unordered_map<lowir::SymbolId, Address> identities_;
    std::unordered_map<lowir::SymbolId, Error> unsupported_;

    explicit Globals(Memory& memory) : memory_(memory) {}
public:
    Globals(const Globals&) = delete;
    Globals& operator=(const Globals&) = delete;
    Globals(Globals&& other) noexcept;
    Globals& operator=(Globals&& other) noexcept = delete;
    ~Globals();

    // Allocates ordinary scalar and structured definitions. Unsupported symbols
    // are remembered and reported only when looked up.
    static Result<Globals> create(const lowir::Program&, Memory&);

    // Returns allocated global storage or an opaque function/RTTI identity.
    // Ordinary data declarations and unknown ids report missing_symbol;
    // unsupported definitions report their reason.
    Result<Address> address(lowir::SymbolId) const;
    // Code and imported RTTI identities are opaque interpreter tokens. They can
    // be stored/compared, used by typed local calls or passed to the exception
    // ABI, but never dereferenced as machine-code bytes.
    Result<lowir::SymbolId> symbol(Address) const;
    Result<Address> load_address(lowir::SymbolId id) const { return address(id); }
};

} } // namespace cxc::interpret
