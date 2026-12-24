// SPDX-License-Identifier: Apache-2.0
#include "include/cx/integer_format.hpp"
using usize = __SIZE_TYPE__;
using imax = __INTMAX_TYPE__;
using umax = __UINTMAX_TYPE__;
extern "C" int* cx_errno_location() noexcept;

namespace
{
struct Writer
{
    char* data;
    usize capacity;
    usize count = 0;
    int error = 0;

    usize room() const noexcept
    {
        return capacity && count < capacity - 1 ? capacity - 1 - count : 0;
    }
    bool reserve_count(usize size) noexcept
    {
        if (error) return false;
        if (size > usize(__INT_MAX__) - count) { error = 75; return false; }
        return true;
    }
    void text(const char* source, usize size) noexcept
    {
        if (!reserve_count(size)) return;
        const usize available = room();
        const usize saved = size < available ? size : available;
        for (usize i = 0; i < saved; ++i) data[count + i] = source[i];
        count += size;
    }
    void repeat(char value, usize size) noexcept
    {
        if (!reserve_count(size)) return;
        const usize available = room();
        const usize saved = size < available ? size : available;
        for (usize i = 0; i < saved; ++i) data[count + i] = value;
        count += size;
    }
    void character(char value) noexcept { text(&value, 1); }
    void terminate() noexcept
    {
        if (data && capacity) data[count < capacity ? count : capacity - 1] = 0;
    }
};

enum class Length { normal, hh, h, l, ll, j, z, t, capital_l };
struct Conversion
{
    bool left = false, plus = false, space = false, alternate = false, zero = false;
    bool has_precision = false;
    usize width = 0, precision = 0;
    Length length = Length::normal;
};

bool decimal(const char*& input, usize& result, Writer& writer) noexcept
{
    while (*input >= '0' && *input <= '9')
    {
        const unsigned digit = static_cast<unsigned>(*input++ - '0');
        if (result > (usize(__INT_MAX__) - digit) / 10)
        { writer.error = 75; return false; }
        result = result * 10 + digit;
    }
    return true;
}

imax signed_argument(__builtin_va_list& args, Length length) noexcept
{
    switch (length)
    {
    case Length::hh: return static_cast<signed char>(__builtin_va_arg(args, int));
    case Length::h: return static_cast<short>(__builtin_va_arg(args, int));
    case Length::l: return __builtin_va_arg(args, long);
    case Length::ll: return __builtin_va_arg(args, long long);
    case Length::j: return __builtin_va_arg(args, imax);
    case Length::z: case Length::t: return __builtin_va_arg(args, __PTRDIFF_TYPE__);
    default: return __builtin_va_arg(args, int);
    }
}
umax unsigned_argument(__builtin_va_list& args, Length length) noexcept
{
    switch (length)
    {
    case Length::hh: return static_cast<unsigned char>(__builtin_va_arg(args, int));
    case Length::h: return static_cast<unsigned short>(__builtin_va_arg(args, int));
    case Length::l: return __builtin_va_arg(args, unsigned long);
    case Length::ll: return __builtin_va_arg(args, unsigned long long);
    case Length::j: return __builtin_va_arg(args, umax);
    case Length::z: return __builtin_va_arg(args, __SIZE_TYPE__);
    case Length::t: return __builtin_va_arg(args, __UINTPTR_TYPE__);
    default: return __builtin_va_arg(args, unsigned int);
    }
}

void number(Writer& writer, const Conversion& conversion, umax value, unsigned base,
            bool uppercase, bool signed_value, bool negative, bool pointer) noexcept
{
    const bool nonzero = value != 0;
    char digits[sizeof(umax) * 8];
    usize length = 0;
    const char* alphabet = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    if (value || !conversion.has_precision || conversion.precision)
    {
        do
        {
            digits[length++] = alphabet[value % base];
            value /= base;
        } while (value);
    }
    usize zeroes = conversion.has_precision && conversion.precision > length
        ? conversion.precision - length : 0;
    if (conversion.alternate && base == 8 && (!length || digits[length - 1] != '0') && !zeroes)
        zeroes = 1;
    char sign = negative ? '-' : signed_value && conversion.plus ? '+'
        : signed_value && conversion.space ? ' ' : 0;
    const bool prefix = pointer || (conversion.alternate && base == 16 && nonzero);
    const usize fixed = length + zeroes + (sign ? 1 : 0) + (prefix ? 2 : 0);
    const usize padding = conversion.width > fixed ? conversion.width - fixed : 0;
    const bool zero_padding = conversion.zero && !conversion.left && !conversion.has_precision;
    if (!conversion.left && !zero_padding) writer.repeat(' ', padding);
    if (sign) writer.character(sign);
    if (prefix) writer.text(uppercase ? "0X" : "0x", 2);
    if (zero_padding) writer.repeat('0', padding);
    writer.repeat('0', zeroes);
    while (length) writer.character(digits[--length]);
    if (conversion.left) writer.repeat(' ', padding);
}

void render(Writer& writer, const char* input, __builtin_va_list& args) noexcept
{
    while (*input && !writer.error)
    {
        if (*input != '%')
        {
            const char* start = input;
            while (*input && *input != '%') ++input;
            writer.text(start, usize(input - start));
            continue;
        }
        ++input;
        if (*input == '%') { writer.character('%'); ++input; continue; }
        Conversion conversion;
        bool flags = true;
        while (flags)
        {
            switch (*input)
            {
            case '-': conversion.left = true; ++input; break;
            case '+': conversion.plus = true; ++input; break;
            case ' ': conversion.space = true; ++input; break;
            case '#': conversion.alternate = true; ++input; break;
            case '0': conversion.zero = true; ++input; break;
            default: flags = false; break;
            }
        }
        if (*input == '*')
        {
            ++input;
            const int width = __builtin_va_arg(args, int);
            if (width == -__INT_MAX__ - 1) { writer.error = 75; return; }
            conversion.left = conversion.left || width < 0;
            conversion.width = static_cast<usize>(width < 0 ? -width : width);
        }
        else if (!decimal(input, conversion.width, writer)) return;
        if (*input == '.')
        {
            ++input;
            conversion.has_precision = true;
            if (*input == '*')
            {
                ++input;
                const int precision = __builtin_va_arg(args, int);
                conversion.has_precision = precision >= 0;
                if (precision >= 0) conversion.precision = static_cast<usize>(precision);
            }
            else if (!decimal(input, conversion.precision, writer)) return;
        }
        if (*input == 'h')
        {
            ++input;
            conversion.length = *input == 'h' ? (++input, Length::hh) : Length::h;
        }
        else if (*input == 'l')
        {
            ++input;
            conversion.length = *input == 'l' ? (++input, Length::ll) : Length::l;
        }
        else if (*input == 'j') { ++input; conversion.length = Length::j; }
        else if (*input == 'z') { ++input; conversion.length = Length::z; }
        else if (*input == 't') { ++input; conversion.length = Length::t; }
        else if (*input == 'L') { ++input; conversion.length = Length::capital_l; }
        if (!*input) { writer.error = 22; return; }
        const char code = *input++;
        if (code == 'd' || code == 'i')
        {
            if (conversion.length == Length::capital_l) { writer.error = 22; return; }
            const imax value = signed_argument(args, conversion.length);
            const bool negative = value < 0;
            const umax magnitude = negative ? umax(0) - static_cast<umax>(value) : static_cast<umax>(value);
            number(writer, conversion, magnitude, 10, false, true, negative, false);
        }
        else if (code == 'u' || code == 'o' || code == 'x' || code == 'X')
        {
            if (conversion.length == Length::capital_l) { writer.error = 22; return; }
            number(writer, conversion, unsigned_argument(args, conversion.length),
                   code == 'o' ? 8 : code == 'u' ? 10 : 16, code == 'X', false, false, false);
        }
        else if (code == 'p')
        {
            if (conversion.length != Length::normal) { writer.error = 22; return; }
            const auto pointer = __builtin_va_arg(args, void*);
            number(writer, conversion, reinterpret_cast<__UINTPTR_TYPE__>(pointer), 16, false, false, false, true);
        }
        else if (code == 's' || code == 'c')
        {
            if (conversion.length != Length::normal || (code == 'c' && conversion.has_precision))
            { writer.error = 22; return; }
            char character = 0;
            const char* text;
            usize length = 0;
            if (code == 'c')
            {
                character = static_cast<char>(static_cast<unsigned char>(__builtin_va_arg(args, int)));
                text = &character; length = 1;
            }
            else
            {
                text = __builtin_va_arg(args, const char*);
                if (!text) text = "(null)";
                while ((!conversion.has_precision || length < conversion.precision) && text[length])
                {
                    if (length == usize(__INT_MAX__)) { writer.error = 75; return; }
                    ++length;
                }
            }
            const usize padding = conversion.width > length ? conversion.width - length : 0;
            if (!conversion.left) writer.repeat(' ', padding);
            writer.text(text, length);
            if (conversion.left) writer.repeat(' ', padding);
        }
        else
        {
            // Floating point, wide strings, positional parameters and %n are
            // outside this profile. In particular %n never dereferences an arg.
            writer.error = 22;
            return;
        }
    }
}
}

extern "C" int vsnprintf(char* destination, usize capacity, const char* format, __builtin_va_list original) noexcept
{
    if (!format || (!destination && capacity))
    {
        if (destination && capacity) destination[0] = 0;
        *cx_errno_location() = 22;
        return -1;
    }
    Writer writer{destination, capacity};
    __builtin_va_list args;
    __builtin_va_copy(args, original);
    render(writer, format, args);
    __builtin_va_end(args);
    writer.terminate();
    if (writer.error) { *cx_errno_location() = writer.error; return -1; }
    return static_cast<int>(writer.count);
}
extern "C" int snprintf(char* destination, usize capacity, const char* format, ...) noexcept
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = vsnprintf(destination, capacity, format, args);
    __builtin_va_end(args);
    return result;
}
