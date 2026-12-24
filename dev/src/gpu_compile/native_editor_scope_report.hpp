#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace sema { struct SemanticGraph; }
namespace cxc { namespace gpu_compile {
struct EditorScopeBatchPoint { std::uint32_t location = 0, scope = 0; std::string name; };
struct EditorScopeBatchRow {
    EditorScopeBatchPoint point;
    std::uint32_t resolved_scope = 0, unsupported = 0;
    std::size_t matches = 0;
    std::string state;
};
struct EditorScopeBatchReport {
    std::string requested, used, status, error;
    std::vector<EditorScopeBatchRow> rows;
};
EditorScopeBatchReport describe_editor_scope_batch(const sema::SemanticGraph&,
    const std::vector<EditorScopeBatchPoint>&, const std::string& requested);
} }
