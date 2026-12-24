#include "sema/editor_result_contract.h"
#include "sema/entity_records.h"
#include "sema/function_records.h"
#include "syntax/ast_expressions.h"
#include "lex/string_literal_value.h"

namespace sema {

bool EditorResultContractUnit() {
    FunctionEntity direct{};
    direct.kind = EntityKind::Function;
    if (HasEditorNodiscardContract(nullptr) || HasEditorNodiscardContract(&direct) ||
        EditorNodiscardReason(nullptr) || EditorNodiscardReason(&direct)) return false;
    direct.nodiscard_result = true;
    if (!HasEditorNodiscardContract(&direct) || EditorNodiscardReason(&direct)) return false;
    FunctionEntity selected{};
    selected.kind = EntityKind::Function;
    selected.primary = &direct;
    if (!HasEditorNodiscardContract(&selected) || EditorNodiscardReason(&selected)) return false;
    Entity other{};
    other.kind = EntityKind::Namespace;
    if (HasEditorNodiscardContract(&other) || EditorNodiscardReason(&other)) return false;

    // StringLiteralValue stores code units immediately after its header.
    struct Decoded {
        StringLiteralValue header;
        unsigned char bytes[8];
    } decoded{};
    decoded.header.count = 7;
    decoded.header.element = FundamentalType::Char;
    decoded.header.width = 1;
    decoded.bytes[0] = 'A';
    decoded.bytes[1] = '\n';
    decoded.bytes[2] = 0xc3;
    decoded.bytes[3] = 0xa9;
    decoded.bytes[4] = 0;
    decoded.bytes[5] = 'B';
    decoded.bytes[6] = 0;
    syntax::StringLiteralExpr literal{};
    literal.kind = syntax::ExprKind::Literal;
    literal.has_string_value = true;
    literal.value = &decoded.header;
    direct.nodiscard_reason = &literal;
    const std::string expected("A\n\xc3\xa9\0B", 6);
    auto reason = EditorNodiscardReason(&selected);
    if (!reason || *reason != expected) return false;

    selected.nodiscard_result = true;
    syntax::StringLiteralExpr empty{};
    empty.kind = syntax::ExprKind::Literal;
    empty.has_string_value = true;
    Decoded empty_value{};
    empty_value.header.count = 1;
    empty_value.header.element = FundamentalType::Char;
    empty_value.header.width = 1;
    empty.value = &empty_value.header;
    selected.nodiscard_reason = &empty;
    reason = EditorNodiscardReason(&selected);
    if (!reason || !reason->empty()) return false;
    empty_value.header.element = FundamentalType::WcharT;
    if (EditorNodiscardReason(&selected)) return false;
    empty_value.header.element = FundamentalType::Char;
    empty_value.header.count = 0;
    if (EditorNodiscardReason(&selected)) return false;
    selected.nodiscard_reason = nullptr;
    selected.nodiscard_result = false;
    direct.nodiscard_result = false;
    if (HasEditorNodiscardContract(&selected) || EditorNodiscardReason(&selected)) return false;
    return true;
}

} // namespace sema
