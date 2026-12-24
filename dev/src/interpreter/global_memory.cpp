#include "global_memory.hpp"
#include "lowir/startup_sections.h"
#include "machine/global_data.h"

#include <limits>

namespace cxc { namespace interpret {
namespace {
struct Pending {
    lowir::SymbolId id;
    Address base;
    std::vector<machine::GlobalAddress> fixups;
};

Error failure(ErrorCode code, std::string message, lowir::SymbolId id) {
    Error result{code, std::move(message)};
    result.symbol = id;
    return result;
}
} // namespace

Globals::Globals(Globals&& other) noexcept
    : memory_(other.memory_), addresses_(std::move(other.addresses_)),
      identities_(std::move(other.identities_)), unsupported_(std::move(other.unsupported_)) {
    other.addresses_.clear();
}
Globals::~Globals() {
    for (const auto& entry : addresses_) (void)memory_.release(entry.second);
}

Result<Globals> Globals::create(const lowir::Program& program, Memory& memory) {
    Globals result(memory);
    std::vector<Pending> pending;
    for (lowir::SymbolId id = 0; id < program.symbols.size(); ++id) {
        const auto& symbol = program.symbols[id];
        if (lowir::is_function_kind(symbol.kind) ||
            (symbol.kind == lowir::SymbolKind::GlobalDeclaration && ir_model::is_global_role(symbol.metadata.role)))
            result.identities_.emplace(id, Address{lowir::kNoId, id + 1u, 0});
    }
    for (lowir::SymbolId id = 0; id < program.symbols.size(); ++id) {
        const auto& symbol = program.symbols[id];
        if (symbol.kind != lowir::SymbolKind::GlobalDefinition) continue;
        if (symbol.detail >= program.globals.size())
            return Result<Globals>::failure(failure(ErrorCode::malformed, "invalid global declaration", id));
        if (symbol.metadata.section) {
            const char* section = program.spelling(symbol.metadata.section);
            std::uint32_t priority = 0;
            if (lowir::initializer_section(section, priority) || lowir::finalizer_section(section, priority))
                continue;
        }
        const auto& global = program.globals[symbol.detail];
        if (global.init == lowir::GlobalInit::Data &&
            (global.first_item > program.data_items.size() ||
             global.item_count > program.data_items.size() - global.first_item))
            return Result<Globals>::failure(failure(ErrorCode::malformed, "invalid global data range", id));

        if (global.init == lowir::GlobalInit::Data) {
            // Bound the arithmetic used by the native layout before any allocation.
            std::uint64_t upper = 0;
            for (std::size_t i = 0; i < global.item_count; ++i) {
                const auto& item = program.data_items[global.first_item + i];
                const auto amount = item.kind == lowir::DataItemKind::Zero
                    ? static_cast<std::uint64_t>(item.amount)
                    : lowir::storage_bytes(item.has_address() ? program.pointer_type() : item.type);
                if (amount > UINT64_MAX - upper || UINT64_MAX - upper - amount < 15)
                    return Result<Globals>::failure(failure(ErrorCode::limit, "global size overflow", id));
                upper += amount + 15;
            }
        }
        std::uint32_t alignment = 1;
        const auto size = machine::global_size(program, global, alignment);
        if (size > std::numeric_limits<std::size_t>::max() ||
            size > memory.byte_limit() - memory.live_bytes())
            return Result<Globals>::failure(failure(ErrorCode::limit, "global storage exceeds memory budget", id));
        auto allocation = memory.allocate(static_cast<std::size_t>(size));
        if (!allocation) return Result<Globals>::failure(allocation.error);
        result.addresses_.emplace(id, *allocation);
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size), 0);
        Pending initializer{id, *allocation, {}};
        machine::write_global(program, global, bytes, 0, initializer.fixups);
        auto stored = memory.write_bytes(*allocation, bytes);
        if (!stored) return Result<Globals>::failure(stored.error);
        pending.push_back(std::move(initializer));
    }

    for (const auto& global : pending) {
        for (const auto& fixup : global.fixups) {
            auto target = result.address(fixup.target);
            if (!target) {
                result.unsupported_.emplace(global.id, failure(ErrorCode::unsupported,
                    "initializer refers to an unavailable object or function", global.id));
                break;
            }
            Result<Address> source;
            if (target->allocation == lowir::kNoId && target->generation != 0) {
                // A vtable identity can carry its ABI address-point addend.
                if (fixup.addend < 0 || static_cast<std::uint64_t>(fixup.addend) > std::numeric_limits<std::size_t>::max())
                    return Result<Globals>::failure(failure(ErrorCode::unsupported, "negative or oversized opaque symbol addend", global.id));
                auto identity = *target;
                identity.offset = static_cast<std::size_t>(fixup.addend);
                source = Result<Address>::success(identity);
            } else source = memory.advance(*target, fixup.addend);
            auto destination = memory.advance(global.base, static_cast<std::int64_t>(fixup.offset));
            if (!source) return Result<Globals>::failure(source.error);
            if (!destination) return Result<Globals>::failure(destination.error);
            auto stored = memory.store_pointer(*destination, *source);
            if (!stored) return Result<Globals>::failure(stored.error);
        }
    }
    return Result<Globals>::success(std::move(result));
}

Result<Address> Globals::address(lowir::SymbolId id) const {
    const auto unsupported = unsupported_.find(id);
    if (unsupported != unsupported_.end()) return Result<Address>::failure(unsupported->second);
    const auto entry = addresses_.find(id);
    if (entry != addresses_.end()) return Result<Address>::success(entry->second);
    const auto identity = identities_.find(id);
    if (identity != identities_.end()) return Result<Address>::success(identity->second);
    return Result<Address>::failure(failure(ErrorCode::missing_symbol,
        "global symbol has no defined allocation", id));
}
Result<lowir::SymbolId> Globals::symbol(Address address) const {
    for (const auto& entry : addresses_)
        if (entry.second.allocation == address.allocation && entry.second.generation == address.generation && address.offset == 0)
            return Result<lowir::SymbolId>::success(entry.first);
    if (address.allocation == lowir::kNoId && address.generation != 0 && address.offset == 0) {
        const auto id = static_cast<lowir::SymbolId>(address.generation - 1);
        if (identities_.find(id) != identities_.end()) return Result<lowir::SymbolId>::success(id);
    }
    return Result<lowir::SymbolId>::failure(ErrorCode::invalid_address, "address is not a symbol base identity");
}
} } // namespace cxc::interpret
