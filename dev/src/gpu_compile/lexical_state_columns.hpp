#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// This pass describes lexical regions only. It does not recognize C++ tokens.
enum class LexicalState : std::uint8_t {
    normal,
    line_comment,
    block_comment,
    string_literal,
    character_literal,
    escaped_newline
};

enum class LexicalUnsupportedKind : std::uint8_t {
    raw_string_literal,
    preprocessor_directive
};

struct LexicalUnsupportedCase {
    LexicalUnsupportedKind kind = LexicalUnsupportedKind::raw_string_literal;
    std::size_t offset = 0;
};

struct LexicalStateColumns {
    // One entry for each source byte. Offsets and bytes are preserved exactly.
    std::vector<LexicalState> states;
    std::vector<LexicalUnsupportedCase> unsupported;
};

// Blocks bound the amount of source scanned for each transition summary. A
// zero block size is rejected. Unsupported constructs are reported while the
// byte-state pass continues with conservative ordinary-string handling.
Outcome<LexicalStateColumns> lexical_state_columns_cpu(
    const std::string& source, std::size_t block_size = 256);

Outcome<LexicalStateColumns> lexical_state_columns_gpu(const std::string& source,std::size_t block_size=256);
Outcome<LexicalStateColumns> lexical_state_columns(const std::string&,Device,std::size_t block_size=256);

} } // namespace cxc::gpu_compile
