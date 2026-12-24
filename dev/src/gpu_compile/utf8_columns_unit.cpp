#include "utf8_columns.hpp"

#include <cassert>
#include <cstdint>
#include <string>

using namespace cxc::gpu_compile;

int main() {
    // Put a four-byte scalar across the CUDA block boundary (offset 255).
    std::string source(255, 'x');
    source += "\xf0\x9f\x98\x80";
    source += "\r\n";
    source += "\xe2\x82"; // truncated three-byte scalar

    const Outcome<Utf8Columns> cpu = utf8_columns_cpu(source);
    assert(cpu);
    assert(cpu.value.flags.size() == source.size());
    for (std::size_t i = 0; i < 255; ++i) assert(cpu.value.flags[i] == utf8_scalar_lead);
    assert(cpu.value.flags[255] == utf8_scalar_lead);
    assert(cpu.value.flags[256] == utf8_continuation);
    assert(cpu.value.flags[257] == utf8_continuation);
    assert(cpu.value.flags[258] == utf8_continuation);
    assert(cpu.value.lines[255] == 1);
    assert(cpu.value.columns[255] == 256);
    assert(cpu.value.columns[258] == 256);
    assert(cpu.value.lines[259] == 1 && cpu.value.lines[260] == 1);
    assert(cpu.value.lines[261] == 2 && cpu.value.columns[261] == 1);
    assert(cpu.value.flags[262] == utf8_invalid);
    assert(cpu.value.flags[263] == utf8_invalid);

    const Outcome<Utf8Columns> automatic = utf8_columns(source, Device::automatic);
    assert(automatic);
    assert(automatic.value.flags == cpu.value.flags);
    assert(automatic.value.lines == cpu.value.lines);
    assert(automatic.value.columns == cpu.value.columns);

    // A malformed lead followed by ASCII does not consume the ASCII byte.
    const Outcome<Utf8Columns> malformed = utf8_columns_cpu(std::string("\xe2A", 2));
    assert(malformed);
    assert(malformed.value.flags[0] == utf8_invalid);
    assert(malformed.value.flags[1] == utf8_scalar_lead);

    return 0;
}
