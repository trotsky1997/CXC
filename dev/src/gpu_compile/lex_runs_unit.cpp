#include "lex_runs.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

using cxc::gpu_compile::ByteClass;
using cxc::gpu_compile::boundary_flags;

int main() {
    assert((boundary_flags({}) == std::vector<std::uint8_t>{}));
    assert((boundary_flags({ByteClass::identifier, ByteClass::identifier,
                            ByteClass::digit, ByteClass::space, ByteClass::space,
                            ByteClass::identifier}) ==
            std::vector<std::uint8_t>{1, 0, 0, 1, 0, 1}));
    assert((boundary_flags({ByteClass::quote, ByteClass::identifier,
                            ByteClass::quote}) ==
            std::vector<std::uint8_t>{1, 1, 1}));
    // Each classified non-ASCII byte is an opaque single-byte run.
    assert((boundary_flags({ByteClass::identifier, ByteClass::non_ascii,
                            ByteClass::non_ascii, ByteClass::identifier}) ==
            std::vector<std::uint8_t>{1, 1, 1, 1}));

    // This stage marks boundaries only. Comment, literal, and macro meaning is
    // determined by the later lexer.
}
