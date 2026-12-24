#include "repl_text.hpp"

#include <limits>

namespace cxc { namespace interpret {
namespace {
int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
template<class T = ReplText>
Result<T> bad(std::size_t pos, const char* what) {
    return Result<T>::failure(ErrorCode::syntax,
        std::string(what) + " at source byte " + std::to_string(pos));
}

Result<char> escaped_byte(std::string_view source, std::size_t& position) {
    const auto escape = position - 1;
    if (position == source.size()) return bad<char>(escape, "incomplete escape");
    const char marker = source[position++];
    switch (marker) {
    case '\\': return Result<char>::success('\\');
    case '"': return Result<char>::success('"');
    case '\'': return Result<char>::success('\'');
    case 'n': return Result<char>::success('\n');
    case 'r': return Result<char>::success('\r');
    case 't': return Result<char>::success('\t');
    case 'b': return Result<char>::success('\b');
    case 'f': return Result<char>::success('\f');
    case 'v': return Result<char>::success('\v');
    case 'a': return Result<char>::success('\a');
    case '?': return Result<char>::success('?');
    case 'x': {
        const auto start = position;
        int value = 0;
        while (position < source.size()) {
            const int digit = hex_value(source[position]);
            if (digit < 0) break;
            if (value > 15) return bad<char>(escape, "hex escape exceeds one byte");
            value = value * 16 + digit;
            ++position;
        }
        if (position == start) return bad<char>(escape, "invalid hex escape");
        return Result<char>::success(static_cast<char>(value));
    }
    default:
        if (marker < '0' || marker > '7') return bad<char>(escape, "unknown escape");
        int value = marker - '0';
        for (unsigned digits = 1; digits < 3 && position < source.size() &&
             source[position] >= '0' && source[position] <= '7'; ++digits)
            value = value * 8 + source[position++] - '0';
        if (value > 255) return bad<char>(escape, "octal escape exceeds one byte");
        return Result<char>::success(static_cast<char>(value));
    }
}
}

Result<std::uint8_t> decode_repl_character_literal(std::string_view source) {
    if (source.size() < 3 || source.front() != '\'' || source.back() != '\'')
        return bad<std::uint8_t>(0, "expected one narrow character");
    auto body = source.substr(0, source.size() - 1);
    std::size_t position = 2;
    char ch = body[1];
    if (ch == '\r' || ch == '\n' || ch == '\'')
        return bad<std::uint8_t>(1, "invalid unescaped character");
    if (ch == '\\') {
        const auto decoded = escaped_byte(body, position);
        if (!decoded) return Result<std::uint8_t>::failure(decoded.error.code, decoded.error.message);
        ch = *decoded;
    }
    if (position != body.size())
        return bad<std::uint8_t>(1, "character literal must contain one byte");
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(ch));
}

Result<std::uint8_t> ReplText::at(std::size_t index) const {
    if (index >= bytes_.size())
        return Result<std::uint8_t>::failure(ErrorCode::bounds, "text byte index out of range");
    return Result<std::uint8_t>::success(static_cast<std::uint8_t>(bytes_[index]));
}

Result<ReplText> ReplText::from_literal(std::string_view s, std::size_t limit) {
    std::string out;
    auto append = [&](char c) -> bool {
        if (out.size() >= limit) return false;
        out.push_back(c); return true;
    };
    std::size_t i = 0;
    bool had = false;
    while (i < s.size()) {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
        if (i == s.size()) break;
        if (s[i] == 'R' && i + 1 < s.size() && s[i + 1] == '"') {
            had = true;
            i += 2;
            const auto start = i;
            while (i < s.size() && s[i] != '(') {
                const auto c = static_cast<unsigned char>(s[i]);
                if (i - start == 16 || c < 0x21 || c > 0x7e || c == ')' || c == '\\')
                    return bad(i, "invalid raw string delimiter");
                ++i;
            }
            if (i == s.size()) return bad(i, "missing raw string opening parenthesis");
            const auto delimiter = s.substr(start, i - start);
            const std::string close = ")" + std::string(delimiter) + '"';
            ++i;
            const auto end = s.find(close, i);
            if (end == std::string_view::npos) return bad(i, "unterminated raw string literal");
            if (end - i > limit - out.size()) return bad(i, "text size limit exceeded");
            out.append(s.data() + i, end - i);
            i = end + close.size();
        } else {
            if (s[i] != '"') return bad(i, "expected quoted string literal");
            had = true; ++i;
            bool closed = false;
            while (i < s.size()) {
                char c = s[i++];
                if (c == '"') { closed = true; break; }
                if (c == '\n' || c == '\r') return bad(i - 1, "newline in string literal");
                if (c == '\\') {
                    const auto decoded = escaped_byte(s, i);
                    if (!decoded) return Result<ReplText>::failure(decoded.error.code, decoded.error.message);
                    c = *decoded;
                }
                if (!append(c)) return bad(i - 1, "text size limit exceeded");
            }
            if (!closed) return bad(s.size(), "unterminated string literal");
        }
        if (i < s.size() && s[i] != ' ' && s[i] != '\t' && s[i] != '\r' && s[i] != '\n' &&
            s[i] != '"' && s[i] != 'R')
            return bad(i, "expected adjacent quoted literal");
    }
    if (!had) return bad(0, "expected string literal");
    return Result<ReplText>::success(ReplText(std::move(out)));
}

Result<ReplText> ReplText::concat(const ReplText& other, std::size_t limit) const {
    if (bytes_.size() > limit || other.bytes_.size() > limit - bytes_.size())
        return Result<ReplText>::failure(ErrorCode::limit, "text size limit exceeded");
    std::string out = bytes_; out += other.bytes_;
    return Result<ReplText>::success(ReplText(std::move(out)));
}

std::string ReplText::display() const {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out = "\"";
    bool hex_escape = false;
    for (unsigned char c : bytes_) {
        // A hex escape consumes every following hex digit in the same literal.
        if (hex_escape && c < 128 && hex_value(static_cast<char>(c)) >= 0) out += "\"\"";
        hex_escape = false;
        switch (c) {
        case '\\': out += "\\\\"; break; case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break; case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break; case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break; case '\v': out += "\\v"; break;
        case '\a': out += "\\a"; break;
        default:
            if (c < 0x20 || c == 0x7f) {
                out += "\\x"; out += hex[c >> 4]; out += hex[c & 15];
                hex_escape = true;
            } else out.push_back(static_cast<char>(c));
        }
    }
    out.push_back('"'); return out;
}

} } // namespace cxc::interpret
