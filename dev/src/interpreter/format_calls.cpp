#include "format_calls.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <utility>

namespace cxc { namespace interpret {
namespace {

Result<std::uint8_t> read_byte(Memory& memory, Address base, std::size_t offset) {
    if (offset > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()))
        return Result<std::uint8_t>::failure(ErrorCode::limit, "format string offset is too large");
    auto at = memory.advance(base, static_cast<std::int64_t>(offset));
    if (!at) return Result<std::uint8_t>::failure(at.error);
    auto loaded = memory.load(*at, lowir::TypeKind::U8);
    if (!loaded) return Result<std::uint8_t>::failure(loaded.error);
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(loaded->bits & 0xffu));
}

Result<std::string> read_c_string(Memory& memory, Address base, std::size_t limit,
                                  bool require_terminator) {
    std::string result;
    for (std::size_t i = 0; i < limit; ++i) {
        auto byte = read_byte(memory, base, i);
        if (!byte) return Result<std::string>::failure(byte.error);
        if (*byte == 0) return Result<std::string>::success(std::move(result));
        result.push_back(static_cast<char>(*byte));
    }
    if (require_terminator)
        return Result<std::string>::failure(ErrorCode::bounds, "string has no NUL within memory byte limit");
    return Result<std::string>::success(std::move(result));
}

Result<std::size_t> parse_number(const std::string& text, std::size_t& cursor) {
    std::size_t value = 0;
    while (cursor < text.size() && text[cursor] >= '0' && text[cursor] <= '9') {
        const std::size_t digit = static_cast<std::size_t>(text[cursor] - '0');
        if (value > (std::numeric_limits<std::size_t>::max() - digit) / 10)
            return Result<std::size_t>::failure(ErrorCode::limit, "format width or precision is too large");
        value = value * 10 + digit;
        ++cursor;
    }
    return Result<std::size_t>::success(value);
}

Result<Scalar> take_integer(const std::vector<RuntimeValue>& args, std::size_t& index) {
    if (index >= args.size())
        return Result<Scalar>::failure(ErrorCode::malformed, "not enough arguments for format string");
    const auto* scalar = std::get_if<Scalar>(&args[index++]);
    if (!scalar || !integer_kind(scalar->kind))
        return Result<Scalar>::failure(ErrorCode::type, "integer format conversion requires an integer scalar");
    return Result<Scalar>::success(*scalar);
}

Result<Address> take_address(const std::vector<RuntimeValue>& args, std::size_t& index) {
    if (index >= args.size())
        return Result<Address>::failure(ErrorCode::malformed, "not enough arguments for format string");
    const auto* address = std::get_if<Address>(&args[index++]);
    if (!address)
        return Result<Address>::failure(ErrorCode::type, "%s requires a local Address");
    return Result<Address>::success(*address);
}

std::string unsigned_digits(std::uint64_t value, unsigned base) {
    static constexpr char digits[] = "0123456789abcdef";
    char buffer[sizeof(value) * 8];
    std::size_t count = 0;
    do {
        buffer[count++] = digits[value % base];
        value /= base;
    } while (value != 0);
    std::string result;
    result.reserve(count);
    while (count != 0) result.push_back(buffer[--count]);
    return result;
}

bool append_bounded(std::string& output, const std::string& text, std::size_t budget) {
    if (text.size() > budget - output.size()) return false;
    output.append(text);
    return true;
}

bool append_padded(std::string& output, const std::string& text, std::size_t width,
                   std::size_t budget) {
    if (width <= text.size()) return append_bounded(output, text, budget);
    const std::size_t padding = width - text.size();
    if (padding > budget - output.size() || text.size() > budget - output.size() - padding)
        return false;
    output.append(padding, ' ');
    output.append(text);
    return true;
}

} // namespace

Result<std::string> format_call(Memory& memory, Address format,
                                const std::vector<RuntimeValue>& arguments,
                                std::size_t output_budget) {
    std::string format_text;
    const std::size_t scan_limit = memory.byte_limit();
    bool terminated = false;
    for (std::size_t i = 0; i < scan_limit; ++i) {
        auto byte = read_byte(memory, format, i);
        if (!byte) return Result<std::string>::failure(byte.error);
        if (*byte == 0) { terminated = true; break; }
        format_text.push_back(static_cast<char>(*byte));
    }
    if (!terminated)
        return Result<std::string>::failure(ErrorCode::bounds, "format string has no NUL within memory byte limit");

    std::string output;
    std::size_t argument = 0;
    for (std::size_t cursor = 0; cursor < format_text.size();) {
        if (format_text[cursor] != '%') {
            if (output.size() >= output_budget)
                return Result<std::string>::failure(ErrorCode::limit, "formatted output budget exceeded");
            output.push_back(format_text[cursor++]);
            continue;
        }
        ++cursor;
        if (cursor < format_text.size() && format_text[cursor] == '%') {
            if (output.size() >= output_budget)
                return Result<std::string>::failure(ErrorCode::limit, "formatted output budget exceeded");
            output.push_back('%');
            ++cursor;
            continue;
        }

        auto width_result = parse_number(format_text, cursor);
        if (!width_result) return Result<std::string>::failure(width_result.error);
        const std::size_t width = *width_result;
        bool has_precision = false;
        std::size_t precision = 0;
        if (cursor < format_text.size() && format_text[cursor] == '.') {
            has_precision = true;
            ++cursor;
            auto precision_result = parse_number(format_text, cursor);
            if (!precision_result) return Result<std::string>::failure(precision_result.error);
            precision = *precision_result;
        }
        if (width > output_budget || precision > output_budget)
            return Result<std::string>::failure(ErrorCode::limit, "format width or precision exceeds output budget");
        if (cursor >= format_text.size())
            return Result<std::string>::failure(ErrorCode::malformed, "incomplete format conversion");
        const char conversion = format_text[cursor++];
        std::string text;

        if (conversion == 'd' || conversion == 'u' || conversion == 'x') {
            auto value = take_integer(arguments, argument);
            if (!value) return Result<std::string>::failure(value.error);
            if (conversion == 'd') {
                const bool negative = signed_value(*value) < 0;
                const std::uint64_t magnitude = negative
                    ? static_cast<std::uint64_t>(-(signed_value(*value) + 1)) + 1
                    : static_cast<std::uint64_t>(signed_value(*value));
                std::string digits = unsigned_digits(magnitude, 10);
                if (has_precision && precision == 0 && magnitude == 0) digits.clear();
                if (precision > digits.size()) digits.insert(0, precision - digits.size(), '0');
                if (negative) text.push_back('-');
                text += digits;
            } else {
                text = unsigned_digits(value->bits & integer_mask(value->kind), conversion == 'x' ? 16u : 10u);
                if (has_precision && precision == 0 && text == "0") text.clear();
                if (precision > text.size()) text.insert(0, precision - text.size(), '0');
            }
        } else if (conversion == 'c') {
            if (has_precision)
                return Result<std::string>::failure(ErrorCode::malformed, "precision is not supported for %c");
            auto value = take_integer(arguments, argument);
            if (!value) return Result<std::string>::failure(value.error);
            text.push_back(static_cast<char>(value->bits & 0xffu));
        } else if (conversion == 's') {
            auto address = take_address(arguments, argument);
            if (!address) return Result<std::string>::failure(address.error);
            auto string = read_c_string(memory, *address, has_precision ? precision : memory.byte_limit(), !has_precision);
            if (!string) return Result<std::string>::failure(string.error);
            text = std::move(*string);
            if (has_precision && text.size() > precision) text.resize(precision);
        } else {
            return Result<std::string>::failure(ErrorCode::unsupported, "unsupported format conversion");
        }
        if (!append_padded(output, text, width, output_budget))
            return Result<std::string>::failure(ErrorCode::limit, "formatted output budget exceeded");
    }
    return Result<std::string>::success(std::move(output));
}

} } // namespace cxc::interpret
