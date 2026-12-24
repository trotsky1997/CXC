// SPDX-License-Identifier: Apache-2.0
#include "cx/filesystem_relative_owned.hpp"
#include <cstddef>

namespace cx::filesystem {
namespace {

constexpr path_spelling resolve_spelling(path_spelling spelling) noexcept {
    return spelling == path_spelling::native ? native_path_spelling() : spelling;
}

template <typename CharT>
constexpr bool is_sep(CharT ch, path_spelling spelling) noexcept {
    if (spelling == path_spelling::windows) {
        return ch == CharT('/') || ch == CharT('\\');
    }
    return ch == CharT('/');
}

template <typename CharT>
constexpr CharT preferred_sep(path_spelling spelling) noexcept {
    return spelling == path_spelling::windows ? CharT('\\') : CharT('/');
}

template <typename CharT>
constexpr bool is_ascii_alpha(CharT ch) noexcept {
    return (ch >= CharT('A') && ch <= CharT('Z')) ||
           (ch >= CharT('a') && ch <= CharT('z'));
}

template <typename CharT>
constexpr bool ascii_iequals(CharT a, CharT b) noexcept {
    auto lower = [](CharT c) noexcept -> CharT {
        return (c >= CharT('A') && c <= CharT('Z'))
                   ? static_cast<CharT>(c - CharT('A') + CharT('a'))
                   : c;
    };
    return lower(a) == lower(b);
}

template <typename CharT>
constexpr bool is_dot(std::basic_string_view<CharT> s) noexcept {
    return s.size() == 1 && s[0] == CharT('.');
}

template <typename CharT>
constexpr bool is_dotdot(std::basic_string_view<CharT> s) noexcept {
    return s.size() == 2 && s[0] == CharT('.') && s[1] == CharT('.');
}

template <typename CharT>
struct parsed_path_prefix {
    std::basic_string_view<CharT> root_name;
    bool has_root_dir = false;
    std::size_t rel_offset = 0;
};

template <typename CharT>
parsed_path_prefix<CharT> parse_root(std::basic_string_view<CharT> input,
                                     path_spelling spelling) noexcept {
    parsed_path_prefix<CharT> result{};
    std::size_t root_end = 0;

    if (spelling == path_spelling::windows) {
        if (input.size() >= 2 && is_ascii_alpha(input[0]) && input[1] == CharT(':')) {
            root_end = 2;
        } else if (input.size() >= 3 && is_sep(input[0], spelling) &&
                   is_sep(input[1], spelling) && !is_sep(input[2], spelling)) {
            if (input.size() >= 4 && (input[2] == CharT('?') || input[2] == CharT('.')) &&
                is_sep(input[3], spelling)) {
                if (input.size() >= 6 && is_ascii_alpha(input[4]) &&
                    input[5] == CharT(':') &&
                    (input.size() == 6 || is_sep(input[6], spelling))) {
                    root_end = 6;
                } else if (input[2] == CharT('?') && input.size() >= 8 &&
                           ascii_iequals(input[4], CharT('U')) &&
                           ascii_iequals(input[5], CharT('N')) &&
                           ascii_iequals(input[6], CharT('C')) &&
                           is_sep(input[7], spelling)) {
                    std::size_t pos = 8;
                    while (pos < input.size() && !is_sep(input[pos], spelling)) ++pos;
                    root_end = pos > 8 ? pos : 7;
                } else {
                    std::size_t pos = 4;
                    while (pos < input.size() && !is_sep(input[pos], spelling)) ++pos;
                    root_end = pos;
                }
            } else {
                std::size_t pos = 2;
                while (pos < input.size() && !is_sep(input[pos], spelling)) ++pos;
                root_end = pos;
            }
        }
    }

    result.root_name = input.substr(0, root_end);
    if (root_end < input.size() && is_sep(input[root_end], spelling)) {
        result.has_root_dir = true;
        std::size_t i = root_end + 1;
        while (i < input.size() && is_sep(input[i], spelling)) ++i;
        result.rel_offset = i;
    } else {
        result.rel_offset = root_end;
    }
    return result;
}

template <typename CharT>
bool same_root_name(std::basic_string_view<CharT> a,
                    std::basic_string_view<CharT> b,
                    path_spelling spelling) noexcept {
    if (a.size() != b.size()) return false;
    if (spelling == path_spelling::posix) return a == b;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (is_sep(a[i], spelling) && is_sep(b[i], spelling)) continue;
        if (a[i] != b[i]) return false;
    }
    return true;
}

template <typename CharT>
struct rel_cursor {
    std::basic_string_view<CharT> rel;
    path_spelling spelling;
    std::size_t pos = 0;
    bool trailing_pending = false;
    bool done = false;

    rel_cursor(std::basic_string_view<CharT> r, path_spelling s) noexcept
        : rel(r), spelling(s), done(r.empty()) {}

    bool next(std::basic_string_view<CharT>& elem) noexcept {
        if (done) return false;
        if (trailing_pending) {
            trailing_pending = false;
            done = true;
            elem = {};
            return true;
        }
        const std::size_t start = pos;
        while (pos < rel.size() && !is_sep(rel[pos], spelling)) ++pos;
        elem = rel.substr(start, pos - start);
        const std::size_t sep_start = pos;
        while (pos < rel.size() && is_sep(rel[pos], spelling)) ++pos;
        if (pos == rel.size()) {
            if (sep_start < pos) trailing_pending = true;
            else done = true;
        }
        return true;
    }
};

template <typename CharT>
bool last_component_is_dotdot(const std::basic_string<CharT>& out,
                              std::size_t base_len,
                              CharT sep) noexcept {
    if (out.size() <= base_len) return false;
    const auto last_sep = out.rfind(sep);
    const std::size_t comp_start =
        (last_sep == std::basic_string<CharT>::npos || last_sep < base_len)
            ? base_len
            : last_sep + 1;
    return is_dotdot(std::basic_string_view<CharT>(out.data(), out.size()).substr(comp_start));
}

template <typename CharT>
std::basic_string<CharT> normalize_impl(std::basic_string_view<CharT> input,
                                        path_spelling spelling) {
    spelling = resolve_spelling(spelling);
    if (input.empty()) return {};

    const auto prefix = parse_root(input, spelling);
    const CharT sep = preferred_sep<CharT>(spelling);

    std::basic_string<CharT> out;
    out.reserve(input.size() + 1);
    for (CharT ch : prefix.root_name) {
        out.push_back(is_sep(ch, spelling) ? sep : ch);
    }
    if (prefix.has_root_dir) out.push_back(sep);
    const std::size_t base_len = out.size();

    const auto rel = input.substr(prefix.rel_offset);
    std::size_t pos = 0;
    bool trailing_sep = false;

    while (pos < rel.size()) {
        const std::size_t start = pos;
        while (pos < rel.size() && !is_sep(rel[pos], spelling)) ++pos;
        const auto comp = rel.substr(start, pos - start);
        const std::size_t sep_start = pos;
        while (pos < rel.size() && is_sep(rel[pos], spelling)) ++pos;
        const bool had_sep_after = (sep_start < pos);

        if (is_dot(comp)) {
            if (out.size() > base_len) trailing_sep = true;
            continue;
        }
        if (is_dotdot(comp)) {
            if (out.size() > base_len && !last_component_is_dotdot(out, base_len, sep)) {
                const auto last_sep = out.rfind(sep);
                const std::size_t comp_start =
                    (last_sep == std::basic_string<CharT>::npos || last_sep < base_len)
                        ? base_len
                        : last_sep + 1;
                if (comp_start > base_len) out.resize(comp_start - 1);
                else out.resize(base_len);
                trailing_sep = (out.size() > base_len) &&
                               !last_component_is_dotdot(out, base_len, sep);
                continue;
            }
            if (prefix.has_root_dir) {
                trailing_sep = false;
                continue;
            }
            if (out.size() > base_len) out.push_back(sep);
            out.push_back(CharT('.'));
            out.push_back(CharT('.'));
            trailing_sep = false;
            continue;
        }

        if (out.size() > base_len) out.push_back(sep);
        out.append(comp);
        trailing_sep = had_sep_after;
    }

    if (out.empty()) {
        out.push_back(CharT('.'));
        return out;
    }
    if (trailing_sep && out.size() > base_len && !last_component_is_dotdot(out, base_len, sep)) {
        out.push_back(sep);
    }
    return out;
}

template <typename CharT>
std::basic_string<CharT> relative_impl(std::basic_string_view<CharT> p,
                                       std::basic_string_view<CharT> base,
                                       path_spelling spelling) {
    spelling = resolve_spelling(spelling);
    const auto pa = parse_root(p, spelling);
    const auto pb = parse_root(base, spelling);

    if (!same_root_name(pa.root_name, pb.root_name, spelling) ||
        pa.has_root_dir != pb.has_root_dir) {
        return {};
    }

    rel_cursor<CharT> ca(p.substr(pa.rel_offset), spelling);
    rel_cursor<CharT> cb(base.substr(pb.rel_offset), spelling);

    std::basic_string_view<CharT> ea, eb;
    bool has_a = ca.next(ea);
    bool has_b = cb.next(eb);
    while (has_a && has_b && ea == eb) {
        has_a = ca.next(ea);
        has_b = cb.next(eb);
    }

    if (!has_a && !has_b) {
        return std::basic_string<CharT>(1, CharT('.'));
    }

    std::size_t up_count = 0;
    for (bool ok = has_b; ok; ok = cb.next(eb)) {
        if (is_dotdot(eb)) {
            if (up_count == 0) return {};
            --up_count;
        } else if (!is_dot(eb) && !eb.empty()) {
            ++up_count;
        }
    }

    if (up_count == 0 && (!has_a || ea.empty())) {
        return std::basic_string<CharT>(1, CharT('.'));
    }

    std::basic_string<CharT> out;
    const CharT sep = preferred_sep<CharT>(spelling);
    for (std::size_t i = 0; i < up_count; ++i) {
        if (!out.empty()) out.push_back(sep);
        out.push_back(CharT('.'));
        out.push_back(CharT('.'));
    }
    for (bool ok = has_a; ok; ok = ca.next(ea)) {
        if (ea.empty()) {
            if (!out.empty() && out.back() != sep) out.push_back(sep);
        } else {
            if (!out.empty()) out.push_back(sep);
            out.append(ea);
        }
    }
    return out;
}

template <typename CharT>
std::basic_string<CharT> proximate_impl(std::basic_string_view<CharT> p,
                                        std::basic_string_view<CharT> base,
                                        path_spelling spelling) {
    auto rel = relative_impl(p, base, spelling);
    if (rel.empty()) return std::basic_string<CharT>(p);
    return rel;
}

} // namespace

std::string lexically_normal(std::string_view p, path_spelling spelling) {
    return normalize_impl(p, spelling);
}

std::string lexically_relative(std::string_view p,
                               std::string_view base,
                               path_spelling spelling) {
    return relative_impl(p, base, spelling);
}

std::string lexically_proximate(std::string_view p,
                                std::string_view base,
                                path_spelling spelling) {
    return proximate_impl(p, base, spelling);
}

std::wstring lexically_normal(std::wstring_view p, path_spelling spelling) {
    return normalize_impl(p, spelling);
}

std::wstring lexically_relative(std::wstring_view p,
                                std::wstring_view base,
                                path_spelling spelling) {
    return relative_impl(p, base, spelling);
}

std::wstring lexically_proximate(std::wstring_view p,
                                 std::wstring_view base,
                                 path_spelling spelling) {
    return proximate_impl(p, base, spelling);
}

std::filesystem::path lexically_normal(const std::filesystem::path& p) {
    return p.lexically_normal();
}

std::filesystem::path lexically_relative(const std::filesystem::path& p,
                                         const std::filesystem::path& base) {
    return p.lexically_relative(base);
}

std::filesystem::path lexically_proximate(const std::filesystem::path& p,
                                          const std::filesystem::path& base) {
    return p.lexically_proximate(base);
}

} // namespace cx::filesystem
