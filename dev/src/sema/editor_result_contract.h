#pragma once

#include <optional>
#include <string>

namespace sema {
struct Entity;

// Reports a nodiscard attribute retained on a direct selected function.
bool HasEditorNodiscardContract(const Entity*) noexcept;

// Returns the decoded ordinary string reason, including an explicitly empty reason.
std::optional<std::string> EditorNodiscardReason(const Entity*);

bool EditorResultContractUnit();
}
