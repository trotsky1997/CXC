// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "filesystem_directory.hpp"

namespace std::filesystem {
// Every status is non-following: a directory symlink is removed as a leaf.
// On failure the standard error-code overload returns uintmax_t(-1), rather
// than exposing a partial count as if the operation had completed.
inline uintmax_t remove_all(const path& supplied, error_code& code) noexcept {
    code.clear();
    constexpr uintmax_t failed = uintmax_t(-1);
    const auto missing = [](const error_code& value) noexcept {
        return value.value() == CX_ENOENT;
    };
    auto root = symlink_status(supplied, code);
    if (code) {
        if (missing(code)) { code.clear(); return 0; }
        return failed;
    }
    if (!exists(root)) return 0;
    struct frame { path directory; directory_iterator next; };
    vector<frame> stack;
    vector<path> postorder;
#if defined(__cpp_exceptions)
    try {
#endif
        if (is_directory(root)) {
            // A trailing separator would force the kernel to follow a
            // symlink even when the status call asks to inspect the leaf.
            if (!supplied.has_filename() && supplied.has_relative_path()) {
                const auto leaf = symlink_status(supplied.parent_path(), code);
                if (code) return failed;
                if (is_symlink(leaf)) {
                    code.assign(CX_ENOTDIR, std::system_category());
                    return failed;
                }
            }
            directory_iterator first(supplied, directory_options::none, code);
            if (code) return failed;
            stack.push_back(frame{supplied, std::move(first)});
            while (!stack.empty()) {
                auto& top = stack.back();
                if (top.next == directory_iterator()) {
                    postorder.push_back(top.directory);
                    stack.pop_back();
                    continue;
                }
                path child = top.next->path();
                top.next.increment(code);
                if (code) return failed;
                auto state = symlink_status(child, code);
                if (code) {
                    if (missing(code)) { code.clear(); continue; }
                    return failed;
                }
                if (!exists(state)) continue;
                if (is_directory(state)) {
                    directory_iterator nested(child, directory_options::none, code);
                    if (code) return failed;
                    stack.push_back(frame{std::move(child), std::move(nested)});
                } else postorder.push_back(std::move(child));
            }
        } else postorder.push_back(supplied);
#if defined(__cpp_exceptions)
    } catch (...) {
        code.assign(CX_ENOMEM, std::system_category());
        return failed;
    }
#endif
    uintmax_t removed = 0;
    for (const auto& item : postorder) {
        error_code current;
        if (filesystem::remove(item, current)) ++removed;
        else if (current && !missing(current)) { code = current; return failed; }
    }
    return removed;
}

inline uintmax_t remove_all(const path& supplied) {
    error_code code;
    const auto removed = remove_all(supplied, code);
    if (code) cx::detail::fs::raise("remove_all", supplied, code);
    return removed;
}
}
