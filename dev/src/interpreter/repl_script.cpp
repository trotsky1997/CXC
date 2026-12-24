#include "repl_script.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace cxc { namespace interpret {
namespace {
enum class Lex { normal, single_quote, double_quote, raw_string, line_comment, block_comment };
struct Scan { std::vector<ScriptStatement> out; std::optional<ScriptDiagnostic> error; std::size_t pending = 0; };

bool ident(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool hex_digit(char c) { return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

// Find the end of a numeric token for segmentation only. The lexer handles
// spelling, suffixes, ranges and types. Rescanning pending input on feed()
// also handles separators and base prefixes split across chunks.
std::size_t numeric_end(std::string_view s, std::size_t begin) {
    const bool hex = s[begin] == '0' && begin + 1 < s.size() &&
                     (s[begin + 1] == 'x' || s[begin + 1] == 'X');
    const bool binary = s[begin] == '0' && begin + 1 < s.size() &&
                        (s[begin + 1] == 'b' || s[begin + 1] == 'B');
    auto group_digit = [&](char c) {
        return hex ? hex_digit(c) : binary ? (c == '0' || c == '1') : digit(c);
    };
    std::size_t i = begin + 1;
    while (i < s.size()) {
        const char c = s[i];
        if (ident(c) || c == '.') { ++i; continue; }
        if (c == '\'' && i > begin && group_digit(s[i - 1]) &&
            i + 1 < s.size() && group_digit(s[i + 1])) {
            ++i;
            continue;
        }
        if ((c == '+' || c == '-') &&
            (s[i - 1] == 'e' || s[i - 1] == 'E' || s[i - 1] == 'p' || s[i - 1] == 'P')) {
            ++i;
            continue;
        }
        break;
    }
    return i;
}
std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}
bool declaration_start(std::string_view s) {
    s = trim(s);
    static constexpr std::string_view types[] = {"void", "bool", "char", "short", "int", "long", "signed", "unsigned", "float", "double", "const", "auto"};
    for (auto t : types) if (s.size() >= t.size() && s.substr(0, t.size()) == t &&
        (s.size() == t.size() || !ident(s[t.size()]))) return true;
    return s.rfind("typedef", 0) == 0 || s.rfind("using", 0) == 0 || s.rfind("constexpr", 0) == 0;
}
bool expression_line_complete(std::string_view s) {
    s = trim(s);
    if (s.empty() || declaration_start(s) || s.rfind("//", 0) == 0 || s.rfind("/*", 0) == 0) return false;
    const char c = s.back();
    if (std::string_view("+-*/%=&|^!<>,.?::\\").find(c) != std::string_view::npos) return false;
    return s != "return";
}
std::size_t line_at(std::string_view s, std::size_t pos) {
    return 1 + static_cast<std::size_t>(std::count(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(std::min(pos, s.size())), '\n'));
}

// C++ raw delimiters contain at most 16 printable basic characters, excluding
// space, parentheses and backslash. An incomplete opener is rescanned on feed.
bool raw_delimiter_char(char c) {
    return c >= '!' && c <= '~' && c != '(' && c != ')' && c != '\\';
}

Scan scan(std::string_view s, std::size_t start, bool newline_end, bool end_of_input) {
    Scan r; std::vector<char> groups; Lex lex = Lex::normal; bool escape = false;
    bool function_body = false;
    char previous = 0;
    std::size_t stmt = start, i = start, block_at = 0, quote_at = 0;
    auto emit = [&](std::size_t end, ScriptStatementKind kind) {
        auto piece = s.substr(stmt, end - stmt);
        if (!trim(piece).empty()) r.out.push_back({kind, std::string(piece), stmt, end, line_at(s, stmt), line_at(s, end ? end - 1 : end)});
        stmt = end;
    };
    for (; i < s.size(); ++i) {
        char c = s[i], n = i + 1 < s.size() ? s[i + 1] : '\0';
        if (lex == Lex::line_comment) { if (c == '\n') lex = Lex::normal; else continue; }
        else if (lex == Lex::block_comment) { if (c == '*' && n == '/') { ++i; lex = Lex::normal; } continue; }
        else if (lex == Lex::single_quote || lex == Lex::double_quote) {
            if (escape) escape = false; else if (c == '\\') escape = true;
            else if ((lex == Lex::single_quote && c == '\'') || (lex == Lex::double_quote && c == '"')) lex = Lex::normal;
            continue;
        } else {
            if (c == '/' && n == '/') { lex = Lex::line_comment; ++i; continue; }
            if (c == '/' && n == '*') { lex = Lex::block_comment; block_at = i; ++i; continue; }
            if (digit(c) && (i == start || !ident(s[i - 1]))) {
                i = numeric_end(s, i) - 1;
                continue;
            }
            if (c == 'R' && n == '"' && (i == start || !ident(s[i - 1]))) {
                const std::size_t delimiter_begin = i + 2;
                std::size_t open = delimiter_begin;
                while (open < s.size() && open - delimiter_begin < 16 && raw_delimiter_char(s[open])) ++open;
                if (open == s.size()) {
                    lex = Lex::raw_string; quote_at = i;
                    break;
                }
                if (s[open] == '(') {
                    const std::string closing = ")" + std::string(s.substr(delimiter_begin, open - delimiter_begin)) + '"';
                    const auto close = s.find(closing, open + 1);
                    if (close == std::string_view::npos) {
                        lex = Lex::raw_string; quote_at = i;
                        break;
                    }
                    i = close + closing.size() - 1;
                    previous = '"';
                    continue;
                }
            }
            if (c == '\'') { lex = Lex::single_quote; quote_at = i; continue; }
            if (c == '"') { lex = Lex::double_quote; quote_at = i; continue; }
        }
        if (lex != Lex::normal) continue;
        if (c == '{' && groups.empty()) function_body = previous == ')';
        if (!std::isspace(static_cast<unsigned char>(c))) previous = c;
        if (c == '(' || c == '[' || c == '{') { groups.push_back(c); continue; }
        if (c == ')' || c == ']' || c == '}') {
            char want = c == ')' ? '(' : c == ']' ? '[' : '{';
            if (groups.empty() || groups.back() != want) { r.error = ScriptDiagnostic{ScriptIncompleteKind::unmatched_closer, "unmatched closing delimiter", i, line_at(s, i)}; return r; }
            groups.pop_back();
            if (c == '}' && groups.empty() && function_body)
                emit(i + 1, ScriptStatementKind::function_definition);
            continue;
        }
        if (c == ';' && groups.empty()) {
            emit(i + 1, declaration_start(s.substr(stmt, i + 1 - stmt)) ? ScriptStatementKind::declaration : ScriptStatementKind::expression);
            continue;
        }
        if (newline_end && c == '\n' && groups.empty() && expression_line_complete(s.substr(stmt, i - stmt))) emit(i + 1, ScriptStatementKind::expression);
    }
    r.pending = stmt;
    if (end_of_input) {
        if (lex == Lex::single_quote || lex == Lex::double_quote || lex == Lex::raw_string) r.error = ScriptDiagnostic{ScriptIncompleteKind::unterminated_string, "unterminated string or character literal", quote_at, line_at(s, quote_at)};
        else if (lex == Lex::block_comment) r.error = ScriptDiagnostic{ScriptIncompleteKind::unterminated_block_comment, "unterminated block comment", block_at, line_at(s, block_at)};
        else if (!groups.empty()) r.error = ScriptDiagnostic{ScriptIncompleteKind::unclosed_group, "unclosed delimiter", s.size(), line_at(s, s.size())};
        else if (!trim(s.substr(stmt)).empty()) r.error = ScriptDiagnostic{ScriptIncompleteKind::unfinished_statement, "statement is missing a terminator", stmt, line_at(s, stmt)};
    }
    return r;
}
} // namespace

Result<std::vector<ScriptStatement>> segment_repl_script(std::string_view source) {
    auto x = scan(source, 0, true, true);
    if (x.error) return Result<std::vector<ScriptStatement>>::failure(ErrorCode::syntax, x.error->message + " at line " + std::to_string(x.error->line));
    return Result<std::vector<ScriptStatement>>::success(std::move(x.out));
}
Result<ScriptFeed> ReplScriptSegmenter::feed(std::string_view chunk) {
    if (finished_) return Result<ScriptFeed>::failure(ErrorCode::syntax, "cannot feed a finished REPL script");
    source_.append(chunk.data(), chunk.size());
    auto x = scan(source_, emitted_, true, false);
    if (x.error) return Result<ScriptFeed>::failure(ErrorCode::syntax, x.error->message + " at line " + std::to_string(x.error->line));
    emitted_ = x.pending;
    ScriptFeed result; result.statements = std::move(x.out);
    result.needs_more_input = !trim(std::string_view(source_).substr(emitted_)).empty();
    return Result<ScriptFeed>::success(std::move(result));
}
Result<ScriptFinish> ReplScriptSegmenter::finish() {
    if (finished_) return Result<ScriptFinish>::failure(ErrorCode::syntax, "REPL script was already finished");
    finished_ = true;
    auto x = scan(source_, emitted_, false, true);
    ScriptFinish result; result.statements = std::move(x.out); result.incomplete = std::move(x.error);
    return Result<ScriptFinish>::success(std::move(result));
}
} } // namespace cxc::interpret
