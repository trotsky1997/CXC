// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "filesystem_directory.hpp"
#include "filesystem_links.hpp"
#if !defined(CX_NATIVE_SELECTED_DIRECTORY)
#include "filesystem_relative.hpp"
#endif

namespace cx::detail::fs {

inline bool copy_has(std::filesystem::copy_options options,
                     std::filesystem::copy_options flag) noexcept {
    return (options & flag) != std::filesystem::copy_options::none;
}

inline bool copy_options_valid(std::filesystem::copy_options options) noexcept {
    using O = std::filesystem::copy_options;
    const unsigned value = unsigned(options);
    auto multiple = [](unsigned bits) { return bits && (bits & (bits - 1)); };
    return !(value & ~511u) && !multiple(value & 7u) &&
           !multiple(value & 48u) && !multiple(value & 448u);
}

// Both paths must be absolute and canonicalized before comparison.
inline bool copy_within(std::filesystem::path candidate,
                        const std::filesystem::path& directory) {
    for (;;) {
        if (candidate == directory) return true;
        auto parent = candidate.parent_path();
        if (parent == candidate || parent.empty()) return false;
        candidate = std::move(parent);
    }
}

struct copy_ancestor {
    std::filesystem::path resolved;
    const copy_ancestor* parent;
};

inline void copy_link(const std::filesystem::path& from,
                      const std::filesystem::path& to,
                      std::error_code& code) {
    using namespace std::filesystem;
    auto state = symlink_status(from, code);
    if (code) return;
    if (!is_symlink(state)) {
        error(code, CX_EINVAL);
        return;
    }
    auto target = read_symlink(from, code);
    if (code) return;
#if !defined(_WIN64)
    // POSIX preserves the link spelling even for cycles and dangling links.
    create_symlink(target, to, code);
#else
    // Directory links need a distinct creation operation on Windows.
    auto followed = status(from, code);
    if (code && code.value() != CX_ENOENT && code.value() != CX_ENOTDIR) return;
    code.clear();
    if (is_directory(followed)) create_directory_symlink(target, to, code);
    else create_symlink(target, to, code);
#endif
}

inline void copy_tree(const std::filesystem::path& from,
                      const std::filesystem::path& to,
                      std::filesystem::copy_options options,
                      bool descend,
                      const copy_ancestor* ancestors,
                      const std::filesystem::path* output_root,
                      std::error_code& code) {
    using namespace std::filesystem;
    using O = copy_options;
    code.clear();
    const bool inspect_link = copy_has(options, O::copy_symlinks) ||
                              copy_has(options, O::skip_symlinks);
    auto source = inspect_link ? symlink_status(from, code) : status(from, code);
    if (code) return;
    if (!exists(source)) {
        error(code, CX_ENOENT);
        return;
    }
    if (is_symlink(source)) {
        if (copy_has(options, O::skip_symlinks)) return;
        if (copy_has(options, O::copy_symlinks)) {
            copy_link(from, to, code);
            return;
        }
        error(code, CX_EINVAL);
        return;
    }

    if (is_regular_file(source)) {
        if (copy_has(options, O::directories_only)) return;
        path destination = to;
        auto dest_state = status(to, code);
        if (code && code.value() != CX_ENOENT && code.value() != CX_ENOTDIR) return;
        code.clear();
        if (is_directory(dest_state)) destination /= from.filename();
        if (copy_has(options, O::create_symlinks)) {
            // An absolute target remains valid when the destination is elsewhere.
            auto target = absolute(from, code);
            if (!code) create_symlink(target, destination, code);
        } else if (copy_has(options, O::create_hard_links)) {
            create_hard_link(from, destination, code);
        } else {
            // Recursive and symlink policy belongs to this traversal.
            copy_file(from, destination, static_cast<O>(unsigned(options) & 7u), code);
        }
        return;
    }
    if (!is_directory(source)) {
        error(code, CX_EINVAL);
        return;
    }
    if (ancestors && !copy_has(options, O::recursive)) return;
    if (copy_has(options, O::create_symlinks)) {
        error(code, CX_EINVAL);
        return;
    }

    auto resolved = canonical(from, code);
    if (code) return;
    for (auto p = ancestors; p; p = p->parent) {
        if (p->resolved == resolved) {
            error(code, CX_ELOOP);
            return;
        }
    }
    if (output_root && copy_within(resolved, *output_root)) {
        error(code, CX_ELOOP);
        return;
    }
    auto full = absolute(to, code);
    if (code) return;
    auto destination = weakly_canonical(full, code);
    if (code) return;
    if (copy_within(destination, resolved)) {
        error(code, CX_EINVAL);
        return;
    }
    auto dest_state = status(to, code);
    if (code && code.value() != CX_ENOENT && code.value() != CX_ENOTDIR) return;
    code.clear();
    if (exists(dest_state)) {
        if (!is_directory(dest_state)) {
            error(code, CX_ENOTDIR);
            return;
        }
    } else {
        create_directory(to, from, code);
        if (code) return;
    }
    if (!descend) return;
    copy_ancestor current{std::move(resolved), ancestors};
    const path* root = output_root ? output_root : &destination;
    directory_iterator it(from, code), end;
    if (code) return;
    while (it != end) {
        auto child = it->path();
        copy_tree(child, to / child.filename(), options, true, &current, root, code);
        if (code) return;
        it.increment(code);
        if (code) return;
    }
}

} // namespace cx::detail::fs

namespace std::filesystem {

inline void copy_symlink(const path& existing_symlink, const path& new_symlink,
                         error_code& code) noexcept {
    code.clear();
    cx::detail::fs::copy_link(existing_symlink, new_symlink, code);
}

inline void copy_symlink(const path& existing_symlink, const path& new_symlink) {
    error_code code;
    copy_symlink(existing_symlink, new_symlink, code);
    if (code) cx::detail::fs::raise("copy_symlink", existing_symlink, new_symlink, code);
}

inline void copy(const path& from, const path& to, copy_options options, error_code& code) {
    code.clear();
    if (!cx::detail::fs::copy_options_valid(options)) {
        cx::detail::fs::error(code, CX_EINVAL);
        return;
    }
    cx::detail::fs::copy_tree(from, to, options, true, nullptr, nullptr, code);
}

inline void copy(const path& from, const path& to, error_code& code) {
    copy(from, to, copy_options::none, code);
}

inline void copy(const path& from, const path& to, copy_options options) {
    error_code code;
    copy(from, to, options, code);
    if (code) cx::detail::fs::raise("copy", from, to, code);
}

inline void copy(const path& from, const path& to) {
    copy(from, to, copy_options::none);
}

} // namespace std::filesystem
