#pragma once
#include "stages.hpp"
#include <utility>
namespace cxc { namespace gpu_compile {
using PhysicalLexRun=std::pair<std::uint32_t,std::uint32_t>;
struct NativeLexicalHints {
    std::vector<PhysicalLexRun> identifiers;
    std::vector<PhysicalLexRun> comments;
    std::vector<PhysicalLexRun> horizontal_whitespace;
    std::vector<PhysicalLexRun> decimal_digits;
    std::vector<PhysicalLexRun> simple_quoted;
};
Outcome<NativeLexicalHints> native_lexical_hints(const std::string& source,
    const std::vector<ByteClass>& byte_classes,Device requested,bool line_comments);
} }
