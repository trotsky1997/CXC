#pragma once

#include "frame.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Output callbacks report callback failures through the interpreter's Result type.
// The input callback returns -1 at end of input and otherwise a byte in [0, 255].
class HostIO {
public:
    using WriteByte = std::function<Result<bool>(std::uint8_t)>;
    using ReadByte = std::function<Result<int>()>;

    explicit HostIO(WriteByte write, ReadByte read, std::size_t output_budget,
                    std::size_t input_budget = 16u*1024u*1024u);

    // Supports putchar(I32), puts(Address), getchar(), and bounded printf.
    Result<RuntimeValue> dispatch(std::string_view name,
                                  const std::vector<RuntimeValue>& args,
                                  Memory& memory);

private:
    WriteByte write_;
    ReadByte read_;
    std::size_t output_budget_;
    std::size_t output_used_ = 0;
    std::size_t input_budget_, input_used_ = 0;

    Result<bool> emit(std::uint8_t byte);
    Result<int> input();
};

} } // namespace cxc::interpret
