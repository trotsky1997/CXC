// SPDX-License-Identifier: Apache-2.0
#include "exception_type_match.hpp"
#include <limits>
#include <string_view>
#include <vector>

namespace cxc::interpret {
namespace {
using Match = Result<ExceptionTypeMatch>;
std::string_view identity_name(const lowir::Program& program, lowir::SymbolId id) {
    const auto& symbol = program.symbols[id];
    return program.spelling(symbol.metadata.object ? symbol.metadata.object : symbol.name);
}
bool same_type(const lowir::Program& program, lowir::SymbolId a, lowir::SymbolId b) {
    return a == b || (program.symbols[a].metadata.binding != ir_model::SBM_INTERNAL &&
        program.symbols[b].metadata.binding != ir_model::SBM_INTERNAL &&
        identity_name(program, a) == identity_name(program, b));
}
bool rtti_symbol(const lowir::Program& program, lowir::SymbolId id) {
    return id < program.symbols.size() && lowir::is_global_kind(program.symbols[id].kind) &&
        ir_model::is_global_role(program.symbols[id].metadata.role);
}
const lowir::Global* data(const lowir::Program& program, lowir::SymbolId id) {
    if (id >= program.symbols.size()) return nullptr;
    const auto& symbol = program.symbols[id];
    if (symbol.kind != lowir::SymbolKind::GlobalDefinition || symbol.detail >= program.globals.size()) return nullptr;
    const auto& global = program.globals[symbol.detail];
    if (global.init != lowir::GlobalInit::Data || global.first_item > program.data_items.size() ||
        global.item_count > program.data_items.size() - global.first_item) return nullptr;
    return &global;
}
bool scalar(const lowir::DataItem& item, lowir::TypeKind kind) {
    return item.kind == lowir::DataItemKind::Scalar && item.type.kind() == kind &&
        item.constant.kind == lowir::ValueKind::Integer;
}
struct Base {
    lowir::SymbolId type;
    std::int64_t offset;
    bool public_base;
    bool virtual_base;
};
Result<std::vector<Base>> bases(const lowir::Program& program, lowir::SymbolId id) {
    using Ret = Result<std::vector<Base>>;
    const auto fail = [] { return Ret::failure(ErrorCode::malformed, "invalid native class RTTI base layout"); };
    const auto* global = data(program, id);
    if (!global || !global->item_count) return Ret::success({});
    const auto* items = program.data_items.data() + global->first_item;
    if (!items[0].has_address() || items[0].address >= program.symbols.size()) return Ret::success({});
    const auto role = program.symbols[items[0].address].metadata.role;
    if (role != ir_model::SR_RTTI_CLASS && role != ir_model::SR_RTTI_SI && role != ir_model::SR_RTTI_VMI)
        return Ret::success({});
    if (global->item_count < 2 || !items[1].has_address()) return fail();
    if (role == ir_model::SR_RTTI_CLASS) {
        if (global->item_count != 2) return fail();
        return Ret::success({});
    }
    const auto valid_base = [&](const lowir::DataItem& item) {
        return item.has_address() && item.amount == 0 && rtti_symbol(program, item.address);
    };
    if (role == ir_model::SR_RTTI_SI) {
        if (global->item_count != 3 || !valid_base(items[2])) return fail();
        return Ret::success({Base{items[2].address, 0, true, false}});
    }
    if (global->item_count < 4 || !scalar(items[2], lowir::TypeKind::I32) ||
        !scalar(items[3], lowir::TypeKind::I32)) return fail();
    const std::uint64_t count = static_cast<std::uint32_t>(items[3].constant.bits.low);
    if (count > 4096) return Ret::failure(ErrorCode::limit, "interpreted RTTI base count exceeds language budget");
    if (global->item_count != 4 + count * 2) return fail();
    const auto word = program.pointer_type().pointer_bytes() == 4 ? lowir::TypeKind::I32 : lowir::TypeKind::I64;
    std::vector<Base> result;
    for (std::uint64_t n = 0; n < count; ++n) {
        const auto& type = items[4 + n * 2];
        const auto& offset = items[5 + n * 2];
        if (!valid_base(type) || !scalar(offset, word)) return fail();
        std::uint64_t bits = offset.constant.bits.low;
        if (word == lowir::TypeKind::I32) bits &= 0xffffffffu;
        const auto flags = static_cast<unsigned>(bits & 0xffu);
        if (flags & ~3u) return fail();
        const bool virtual_base = (flags & 1u) != 0;
        // Non-virtual bases have a nonnegative byte displacement from this
        // subobject. Virtual entries instead encode a signed vtable-row slot.
        const unsigned width = word == lowir::TypeKind::I32 ? 32 : 64;
        if (!virtual_base && (bits & (std::uint64_t{1} << (width - 1)))) return fail();
        const auto displacement = virtual_base ? 0 : static_cast<std::int64_t>(bits >> 8);
        result.push_back({type.address, displacement, (flags & 2u) != 0, virtual_base});
    }
    return Ret::success(std::move(result));
}
}

bool pointer_exception_type(const lowir::Program& program, lowir::SymbolId id) {
    if (id >= program.symbols.size()) return false;
    const auto& symbol = program.symbols[id];
    if (symbol.kind == lowir::SymbolKind::GlobalDeclaration)
        return identity_name(program, id).substr(0, 5) == "_ZTIP";
    const auto* global = data(program, id);
    if (!global || !global->item_count) return false;
    const auto& first = program.data_items[global->first_item];
    return first.has_address() && first.address < program.symbols.size() &&
        program.symbols[first.address].metadata.role == ir_model::SR_RTTI_POINTER;
}

Match match_exception_type(const lowir::Program& program, lowir::SymbolId thrown, lowir::SymbolId caught) {
    if (!rtti_symbol(program, thrown) || !rtti_symbol(program, caught))
        return Match::failure(ErrorCode::type, "catch matching requires typed RTTI data identities");
    if (same_type(program, thrown, caught)) return Match::success({true, 0});
    if (pointer_exception_type(program, thrown) || pointer_exception_type(program, caught))
        return Match::failure(ErrorCode::unsupported,
            "interpreted pointer catches require identical RTTI; pointer qualification/base conversion is unavailable");
    struct Path {
        lowir::SymbolId type;
        std::int64_t offset;
        bool public_path;
        bool virtual_path;
        std::vector<lowir::SymbolId> parents;
    };
    std::vector<Path> work;
    work.push_back({thrown, 0, true, false, {}});
    unsigned visited = 0, matches = 0;
    bool accessible = false;
    std::int64_t adjustment = 0;
    while (!work.empty()) {
        Path path = std::move(work.back()); work.pop_back();
        if (++visited > 4096 || path.parents.size() > 128)
            return Match::failure(ErrorCode::limit, "interpreted RTTI hierarchy exceeds language budget");
        for (auto parent : path.parents)
            if (same_type(program, parent, path.type))
                return Match::failure(ErrorCode::malformed, "native class RTTI contains an inheritance cycle");
        if (same_type(program, path.type, caught)) {
            if (path.virtual_path)
                return Match::failure(ErrorCode::unsupported,
                    "interpreted class catch requires virtual-base address adjustment, which is unavailable");
            ++matches;
            accessible = accessible || path.public_path;
            adjustment = path.offset;
            continue;
        }
        auto direct = bases(program, path.type);
        if (!direct) return Match::failure(direct.error);
        path.parents.push_back(path.type);
        for (const auto& base : *direct) {
            if (base.offset > std::numeric_limits<std::int64_t>::max() - path.offset)
                return Match::failure(ErrorCode::overflow, "native class RTTI base displacement overflows");
            work.push_back({base.type, path.offset + base.offset, path.public_path && base.public_base,
                path.virtual_path || base.virtual_base, path.parents});
        }
    }
    // Distinct non-virtual paths denote distinct base subobjects, including
    // inaccessible paths. A private second path still makes the base ambiguous.
    return Match::success({matches == 1 && accessible, matches == 1 && accessible ? adjustment : 0});
}
}
