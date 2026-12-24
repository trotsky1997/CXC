#include "host_io.hpp"
#include "format_calls.hpp"
#include "line_input.hpp"
#include "line_output.hpp"
#include "read_bytes_calls.hpp"

#include <limits>
#include <utility>

namespace cxc { namespace interpret {
namespace {
Result<Scalar> integer_argument(const RuntimeValue& value, lowir::TypeKind kind) {
    const auto* scalar = std::get_if<Scalar>(&value);
    if (!scalar || scalar->kind != kind)
        return Result<Scalar>::failure(ErrorCode::type, "host I/O argument must be an integer scalar");
    return Result<Scalar>::success(*scalar);
}

Result<RuntimeValue> integer_result(lowir::TypeKind kind, std::uint64_t bits) {
    auto value = make_integer(kind, bits);
    if (!value) return Result<RuntimeValue>::failure(value.error);
    return Result<RuntimeValue>::success(RuntimeValue{*value});
}
}

HostIO::HostIO(WriteByte write, ReadByte read, std::size_t output_budget,std::size_t input_budget)
    : write_(std::move(write)), read_(std::move(read)), output_budget_(output_budget),input_budget_(input_budget) {}

Result<int> HostIO::input() {
    if(!read_)return Result<int>::failure(ErrorCode::external_call,"host input callback is not configured");
    if(input_used_>=input_budget_)return Result<int>::failure(ErrorCode::limit,"host input byte budget exceeded");
    auto byte=read_();
    if(!byte)return byte;
    if(*byte < -1 || *byte > 255)return Result<int>::failure(ErrorCode::malformed,"host input callback returned an invalid byte");
    if(*byte>=0)++input_used_;
    return byte;
}

Result<bool> HostIO::emit(std::uint8_t byte) {
    if (!write_) return Result<bool>::failure(ErrorCode::external_call, "host output callback is not configured");
    if (output_used_ >= output_budget_)
        return Result<bool>::failure(ErrorCode::limit, "host output budget exceeded");
    auto written = write_(byte);
    if (!written) return written;
    ++output_used_;
    return Result<bool>::success(true);
}

Result<RuntimeValue> HostIO::dispatch(std::string_view name,
                                      const std::vector<RuntimeValue>& args,
                                      Memory& memory) {
    if(name=="cx_read_bytes")return read_bytes_call(memory,args,[this]{return input();});
    if(name=="cx_read_line") {
        if(args.size()!=2 || !std::holds_alternative<Address>(args[0]))
            return Result<RuntimeValue>::failure(ErrorCode::type,"cx_read_line requires a local buffer");
        const auto* size=std::get_if<Scalar>(&args[1]);
        if(!size || !integer_kind(size->kind) || size->bits>memory.byte_limit())
            return Result<RuntimeValue>::failure(ErrorCode::limit,"cx_read_line size limit");
        if(!read_)return Result<RuntimeValue>::failure(ErrorCode::external_call,"host input callback is not configured");
        auto result=read_line(memory,std::get<Address>(args[0]),static_cast<std::size_t>(size->bits),[this]{return input();});
        if(!result)return Result<RuntimeValue>::failure(result.error);
        return Result<RuntimeValue>::success(RuntimeValue{*result});
    }
    if(name=="cx_write_bytes" || name=="cx_write_string") {
        const bool counted=name=="cx_write_bytes";
        if(args.size()!=(counted?2u:1u) || !std::holds_alternative<Address>(args[0]))
            return Result<RuntimeValue>::failure(ErrorCode::type,"invalid host byte output arguments");
        std::optional<std::size_t> count;
        if(counted) {
            const auto* size=std::get_if<Scalar>(&args[1]);
            if(!size || !integer_kind(size->kind) || size->bits>memory.byte_limit())
                return Result<RuntimeValue>::failure(ErrorCode::limit,"host byte count exceeds limit");
            count=static_cast<std::size_t>(size->bits);
        }
        auto output=write_local_bytes(memory,std::get<Address>(args[0]),count,
            [this](std::uint8_t byte){return emit(byte);});
        if(!output)return Result<RuntimeValue>::failure(output.error);
        return integer_result(memory.pointer_width()==4?lowir::TypeKind::U32:lowir::TypeKind::I64,*output);
    }
    if (name == "printf") {
        if (args.empty() || !std::holds_alternative<Address>(args.front()))
            return Result<RuntimeValue>::failure(ErrorCode::type, "printf requires a local format string");
        std::vector<RuntimeValue> values(args.begin() + 1, args.end());
        auto formatted = format_call(memory, std::get<Address>(args.front()), values,
                                     output_budget_ - output_used_);
        if (!formatted) return Result<RuntimeValue>::failure(formatted.error);
        if (formatted->size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
            return Result<RuntimeValue>::failure(ErrorCode::overflow, "printf output length exceeds int");
        for (unsigned char byte : *formatted) {
            auto written = emit(byte);
            if (!written) return Result<RuntimeValue>::failure(written.error);
        }
        return integer_result(lowir::TypeKind::I32, formatted->size());
    }
    if (name == "putchar") {
        if (args.size() != 1)
            return Result<RuntimeValue>::failure(ErrorCode::malformed, "putchar expects one argument");
        auto input = integer_argument(args[0], lowir::TypeKind::I32);
        if (!input) return Result<RuntimeValue>::failure(input.error);
        const auto byte = static_cast<std::uint8_t>(input->bits & 0xffu);
        auto written = emit(byte);
        if (!written) return Result<RuntimeValue>::failure(written.error);
        return integer_result(lowir::TypeKind::I32, byte);
    }

    if (name == "puts") {
        if (args.size() != 1)
            return Result<RuntimeValue>::failure(ErrorCode::malformed, "puts expects one address");
        const auto* address = std::get_if<Address>(&args[0]);
        if (!address)
            return Result<RuntimeValue>::failure(ErrorCode::type, "puts expects a local Address");

        Address cursor = *address;
        for (;;) {
            auto byte_address = memory.advance(cursor, 0);
            if (!byte_address) return Result<RuntimeValue>::failure(byte_address.error);
            auto loaded = memory.load(*byte_address, lowir::TypeKind::U8);
            if (!loaded) return Result<RuntimeValue>::failure(loaded.error);
            const auto byte = static_cast<std::uint8_t>(loaded->bits & 0xffu);
            if (byte == 0) break;
            auto written = emit(byte);
            if (!written) return Result<RuntimeValue>::failure(written.error);
            auto next = memory.advance(cursor, 1);
            if (!next) return Result<RuntimeValue>::failure(next.error);
            cursor = *next;
        }
        auto newline = emit(static_cast<std::uint8_t>('\n'));
        if (!newline) return Result<RuntimeValue>::failure(newline.error);
        return integer_result(lowir::TypeKind::I32, 0);
    }

    if (name == "getchar") {
        if (!args.empty())
            return Result<RuntimeValue>::failure(ErrorCode::malformed, "getchar expects no arguments");
        if (!read_)
            return Result<RuntimeValue>::failure(ErrorCode::external_call, "host input callback is not configured");
        auto byte = input();
        if (!byte) return Result<RuntimeValue>::failure(byte.error);
        if (*byte < -1 || *byte > 255)
            return Result<RuntimeValue>::failure(ErrorCode::malformed, "host input callback returned an invalid byte");
        const std::int32_t result = *byte == -1 ? -1 : *byte;
        return integer_result(lowir::TypeKind::I32, static_cast<std::uint32_t>(result));
    }

    return Result<RuntimeValue>::failure(ErrorCode::unsupported, "unsupported host I/O function");
}

} } // namespace cxc::interpret
