#include "sema/editor_result_contract.h"
#include "sema/entity_records.h"
#include "sema/function_records.h"
#include "sema/string_literals.h"
#include "syntax/ast_expressions.h"
#include "support/unicode/utf8.h"

#include <cstdint>
#include <vector>

namespace sema {
namespace {

bool ValidUtf8(const std::string& text) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
    for (std::size_t i = 0; i < text.size();) {
        const auto decoded = DecodeUtf8(bytes + i, text.size() - i);
        if (decoded.status != Utf8DecodeStatus::Ok) return false;
        i += decoded.length;
    }
    return true;
}

std::optional<std::string> DecodeReason(const syntax::Expr* expression) {
    if (!expression || expression->kind != syntax::ExprKind::Literal) return std::nullopt;
    const auto& literal = *static_cast<const syntax::LiteralExpr*>(expression);
    if (literal.has_string_value) {
        const auto* value = literal.string_value();
        if (!value || value->element != FundamentalType::Char || value->width != 1 ||
            !value->count || value->unit(value->count - 1) != 0)
            return std::nullopt;
        if (literal.spelling.text && literal.spelling.length) {
            StringLiteralFacts written{};
            if (!AnalyzeStringLiteral(literal.spelling, written, true) || written.suffix_length)
                return std::nullopt;
        }
    }
    std::vector<uint64_t> scratch;
    StringLiteralFacts facts{};
    const auto units = ReadStringCodeUnits(literal, scratch, &facts);
    if (!units || facts.element != FundamentalType::Char || facts.suffix_length ||
        units[units.size() - 1] != 0)
        return std::nullopt;
    std::string result;
    result.reserve(units.size() - 1);
    for (std::size_t i = 0; i + 1 < units.size(); ++i) {
        if (units[i] > 0xff) return std::nullopt;
        result.push_back(static_cast<char>(static_cast<unsigned char>(units[i])));
    }
    if (!ValidUtf8(result)) return std::nullopt;
    return result;
}

} // namespace

bool HasEditorNodiscardContract(const Entity* entity) noexcept {
    if (!entity || entity->kind != EntityKind::Function) return false;
    const auto* function = static_cast<const FunctionEntity*>(entity);
    return function->nodiscard_result || (function->primary && function->primary->nodiscard_result);
}

std::optional<std::string> EditorNodiscardReason(const Entity* entity) {
    if (!entity || entity->kind != EntityKind::Function) return std::nullopt;
    const auto* function = static_cast<const FunctionEntity*>(entity);
    if (function->nodiscard_result && function->nodiscard_reason)
        return DecodeReason(function->nodiscard_reason);
    if (function->primary && function->primary->nodiscard_result)
        return DecodeReason(function->primary->nodiscard_reason);
    return std::nullopt;
}

} // namespace sema
