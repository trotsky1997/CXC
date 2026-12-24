#pragma once

#include <cstdint>

namespace sema {

struct FunctionEntity;

// Half-open offsets in the caller's source buffer. A span is present only
// when the producer can associate it with the written exception specification.
struct EditorExceptionSpan
{
    uint32_t begin = 0;
    uint32_t end = 0;
    bool present = false;
};

enum class EditorNoexcept : uint8_t
{
    Unknown,
    NonThrowing,
    PotentiallyThrowing
};

struct EditorExceptionFacts
{
    EditorNoexcept noexcept_value = EditorNoexcept::Unknown;
    EditorExceptionSpan specification;
};

// The span must describe this declaration's written exception specification.
// Interned function types can omit a written noexcept(false) in C++17 and
// earlier language modes. In that case the declared value remains unknown.
// The returned facts own no pointers into the semantic graph.
EditorExceptionFacts GetEditorExceptionFacts(const FunctionEntity& function,
                                            EditorExceptionSpan specification = {});

bool EditorExceptionFactsUnitTest();

} // namespace sema
