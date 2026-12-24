#include "repl.hpp"

#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {
namespace {
constexpr std::size_t max_source_bytes = 1024u * 1024u;
constexpr std::size_t max_tokens = 65536u;

bool ascii_alpha(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
bool digit(char c) noexcept { return c >= '0' && c <= '9'; }
bool binary_digit(char c) noexcept { return c == '0' || c == '1'; }
bool hex_digit(char c) noexcept {
    return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
bool read_digits(std::string_view source, std::size_t& position, bool (*valid)(char)) {
    while (position < source.size() && valid(source[position])) {
        ++position;
        if (position < source.size() && source[position] == '\'') {
            if (position + 1 == source.size() || !valid(source[position + 1])) return false;
            ++position;
        }
    }
    return true;
}
bool ident_start(char c) noexcept { return ascii_alpha(c) || c == '_'; }
bool ident_continue(char c) noexcept { return ident_start(c) || digit(c); }
bool raw_delimiter_char(char c) noexcept {
    return c >= '!' && c <= '~' && c != '(' && c != ')' && c != '\\';
}

Result<std::vector<Token>> lex_error(std::size_t offset, const char* message) {
    return Result<std::vector<Token>>::failure(ErrorCode::syntax,
        std::string(message) + " at byte offset " + std::to_string(offset));
}
} // namespace

Result<std::vector<Token>> lex_repl(std::string_view source) {
    if (source.size() > max_source_bytes)
        return lex_error(max_source_bytes, "REPL source exceeds 1 MiB limit");

    std::vector<Token> tokens;
    tokens.reserve(source.size() < 256 ? source.size() + 1 : 256);
    const auto emit = [&](TokenKind kind, std::size_t begin, std::size_t end) -> bool {
        if (tokens.size() >= max_tokens) return false;
        tokens.push_back(Token{kind, std::string(source.substr(begin, end - begin)), begin});
        return true;
    };

    std::size_t i = 0;
    while (i < source.size()) {
        const char c = source[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v') {
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < source.size() && source[i + 1] == '/') {
            i += 2;
            while (i < source.size() && source[i] != '\n' && source[i] != '\r') ++i;
            continue;
        }
        if (c == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            const std::size_t start = i;
            i += 2;
            while (i + 1 < source.size() && !(source[i] == '*' && source[i + 1] == '/')) ++i;
            if (i + 1 >= source.size()) return lex_error(start, "unclosed block comment");
            i += 2;
            continue;
        }
        if (c == 'R' && i + 1 < source.size() && source[i + 1] == '"') {
            const std::size_t start = i;
            i += 2;
            const std::size_t delimiter_start = i;
            while (i < source.size() && source[i] != '(') {
                if (i - delimiter_start == 16 || !raw_delimiter_char(source[i]))
                    return lex_error(start, "invalid raw string delimiter");
                ++i;
            }
            if (i == source.size()) return lex_error(start, "unclosed raw string literal");
            const auto delimiter = source.substr(delimiter_start, i - delimiter_start);
            std::string closer = ")";
            closer.append(delimiter.data(), delimiter.size());
            closer += '"';
            const auto close = source.find(closer, i + 1);
            if (close == std::string_view::npos) return lex_error(start, "unclosed raw string literal");
            i = close + closer.size();
            if (!emit(TokenKind::string_literal, start, i)) return lex_error(start, "REPL token limit exceeded");
            continue;
        }
        if (ident_start(c)) {
            const std::size_t quote = i + ((c == 'u' && i + 1 < source.size() && source[i + 1] == '8') ? 2u : 1u);
            const bool prefix = c == 'u' || c == 'U' || c == 'L';
            if (prefix && quote < source.size() &&
                (source[quote] == '\'' || source[quote] == '"' ||
                 (source[quote] == 'R' && quote + 1 < source.size() && source[quote + 1] == '"')))
                return lex_error(i, "unsupported string or character literal prefix");
        }
        if (c == '\'' || c == '"' ||
            ((c == 'u' || c == 'U' || c == 'L') && i + 1 < source.size() &&
             (source[i + 1] == '\'' || source[i + 1] == '"'))) {
            const std::size_t start = i;
            if (c == 'u' || c == 'U' || c == 'L') ++i;
            const char quote = source[i++];
            bool closed = false;
            while (i < source.size()) {
                if (source[i] == '\\') {
                    i += (i + 1 < source.size()) ? 2 : 1;
                    continue;
                }
                if (source[i] == quote) { ++i; closed = true; break; }
                if (source[i] == '\n' || source[i] == '\r') break;
                ++i;
            }
            if (!closed) return lex_error(start, "unclosed string or character literal");
            if (c != '\'' && c != '"') return lex_error(start, "unsupported string or character literal prefix");
            const auto kind = c == '\'' ? TokenKind::character_literal : TokenKind::string_literal;
            if (!emit(kind, start, i)) return lex_error(start, "REPL token limit exceeded");
            continue;
        }
        if (ident_start(c)) {
            const std::size_t start = i++;
            while (i < source.size() && ident_continue(source[i])) ++i;
            if (!emit(TokenKind::identifier, start, i)) return lex_error(start, "REPL token limit exceeded");
            continue;
        }
        if (digit(c) || (c == '.' && i + 1 < source.size() && digit(source[i + 1]))) {
            const std::size_t start = i;
            bool floating = false;
            const char prefix = c == '0' && i + 1 < source.size() ? source[i + 1] : '\0';
            const bool hexadecimal = prefix == 'x' || prefix == 'X';
            const bool binary = prefix == 'b' || prefix == 'B';
            if (hexadecimal || binary) {
                i += 2;
                const std::size_t digits_start = i;
                if (!read_digits(source, i, hexadecimal ? hex_digit : binary_digit))
                    return lex_error(i, "digit separator must be between digits");
                if (i == digits_start || (binary && i < source.size() && digit(source[i])))
                    return lex_error(start, hexadecimal ? "malformed hexadecimal integer" : "malformed binary integer");
                if (hexadecimal && i < source.size() && (source[i] == '.' || source[i] == 'p' || source[i] == 'P'))
                    return lex_error(start, "unsupported hexadecimal floating literal");
            } else {
                if (c == '.') { floating = true; ++i; }
                if (!read_digits(source, i, digit)) return lex_error(i, "digit separator must be between digits");
                if (i < source.size() && source[i] == '.') {
                    floating = true;
                    ++i;
                    if (!read_digits(source, i, digit)) return lex_error(i, "digit separator must be between digits");
                }
                if (i < source.size() && (source[i] == 'e' || source[i] == 'E')) {
                    floating = true;
                    ++i;
                    if (i < source.size() && (source[i] == '+' || source[i] == '-')) ++i;
                    const std::size_t exponent_start = i;
                    if (!read_digits(source, i, digit)) return lex_error(i, "digit separator must be between digits");
                    if (i == exponent_start) return lex_error(start, "malformed decimal exponent");
                }
            }
            if (floating) {
                if (i < source.size() && (source[i] == 'f' || source[i] == 'F' || source[i] == 'l' || source[i] == 'L')) ++i;
                if (i < source.size() && (source[i] == 'u' || source[i] == 'U' || source[i] == 'l' || source[i] == 'L'))
                    return lex_error(start, "unsupported numeric suffix");
            } else {
                if (i < source.size() && (source[i] == 'u' || source[i] == 'U')) ++i;
                if (i < source.size() && (source[i] == 'l' || source[i] == 'L')) {
                    const char first = source[i++];
                    if (i < source.size() && source[i] == first) ++i;
                }
                if (i < source.size() && ident_continue(source[i]))
                    return lex_error(start, "unsupported numeric suffix");
            }
            if (i < source.size() && (source[i] == 'i' || source[i] == 'j'))
                return lex_error(start, "unsupported numeric literal");
            if (!emit(TokenKind::number, start, i)) return lex_error(start, "REPL token limit exceeded");
            continue;
        }

        static constexpr std::string_view operators[] = {
            ">>=", "<<=", "++", "--", "->", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
            "<=", ">=", "==", "!=", "&&", "||", "<<", ">>",
            "+", "-", "*", "/", "%", "<", ">", "=", "!", "&", "|", "^", "~", ".", "?", ":",
            "(", ")", "{", "}", "[", "]", "::", ";", ","
        };
        std::size_t length = 0;
        for (const auto op : operators) {
            if (op.size() > length && source.substr(i, op.size()) == op) length = op.size();
        }
        if (length == 0) return lex_error(i, "unsupported character");
        if (!emit(TokenKind::punctuation, i, i + length)) return lex_error(i, "REPL token limit exceeded");
        i += length;
    }
    if (tokens.size() >= max_tokens) return lex_error(source.size(), "REPL token limit exceeded");
    tokens.push_back(Token{TokenKind::end, std::string(), source.size()});
    return Result<std::vector<Token>>::success(std::move(tokens));
}

} } // namespace cxc::interpret
