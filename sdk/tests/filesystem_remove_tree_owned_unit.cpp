// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
// The harness supplies a fresh path. Never remove a preexisting fixed name.
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    OwnedFilesystemRoot fixture(argv[1]);
    if (!fixture.create()) return 2;
    const auto outside = fixture.root / "outside";
    const auto target = fixture.root / "target";
    const auto nested = target / "nested";
    if (!fixture.directory(outside) || !fixture.file(outside / "keep") ||
        !fixture.directory(target) || !fixture.directory(nested) || !fixture.file(nested / "item")) return 3;
    std::error_code code;
    const auto link = target / "directory-link";
    fs::create_directory_symlink(outside, link, code);
    const bool has_link = !code;
    if (has_link) fixture.paths.push_back(link);
    else if (code.value() != CX_EPERM && code.value() != CX_EACCES && code.value() != CX_ENOSYS) return 4;
    code.clear();
    const auto count = fs::remove_all(target, code);
    if (code || count != (has_link ? 4u : 3u)) return 5;
    if (!fs::exists(outside / "keep", code) || code) return 6;
    if (fs::exists(target, code) || (code && code.value() != CX_ENOENT)) return 7;
    code.clear();
    if (fs::remove_all(target, code) != 0 || code) return 8;
    const auto remaining = fs::remove_all(fixture.root, code);
    return code || remaining != 3 ? 9 : 0;
}
