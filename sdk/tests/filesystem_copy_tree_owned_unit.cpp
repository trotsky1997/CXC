// SPDX-License-Identifier: Apache-2.0
#include "filesystem_extension_test.hpp"
#include <cassert>
#include <fstream>
#include <string>

// The caller supplies an existing, empty, exclusively owned directory.
// Its lifetime and cleanup belong to the caller.
void filesystem_copy_tree_owned_unit(const std::filesystem::path& root) {
    namespace fs = std::filesystem;
    using O = fs::copy_options;
    std::error_code ec;
    const auto src = root / "source";
    const auto dst = root / "destination";
    fs::create_directory(src, ec);
    assert(!ec);
    fs::create_directory(src / "nested", ec);
    assert(!ec);
    {
        auto name = (src / "top.txt").string();
        std::ofstream file(name.c_str(), std::ios::binary);
        file << "top content";
        assert(file.good());
    }
    {
        auto name = (src / "nested" / "child.txt").string();
        std::ofstream file(name.c_str(), std::ios::binary);
        file << "child content";
        assert(file.good());
    }
    auto read = [](const fs::path& p) {
        auto name = p.string();
        std::ifstream file(name.c_str(), std::ios::binary);
        std::string value;
        char ch;
        while (file.get(ch)) value.push_back(ch);
        assert(file.eof());
        return value;
    };

    fs::copy(src, dst, O::recursive, ec);
    assert(!ec);
    assert(read(dst / "top.txt") == "top content");
    assert(read(dst / "nested" / "child.txt") == "child content");

    fs::copy(src / "top.txt", dst, O::skip_existing, ec);
    assert(!ec);
    fs::copy(src / "top.txt", dst, O::overwrite_existing, ec);
    assert(!ec);
    assert(read(dst / "top.txt") == "top content");

    fs::copy(src, root / "shallow", ec);
    assert(!ec);
    assert(fs::exists(root / "shallow" / "top.txt", ec) && !ec);
    assert(!fs::exists(root / "shallow" / "nested", ec));

    fs::copy(src, src / "inside", O::recursive, ec);
    assert(ec);
    fs::copy(src, src, O::recursive, ec);
    assert(ec);
    fs::copy(src / "missing", root / "missing", ec);
    assert(ec);
    fs::copy(src, root / "invalid", O::skip_existing | O::overwrite_existing, ec);
    assert(ec);

    const auto link = src / "link";
    fs::create_symlink(fs::path("top.txt"), link, ec);
    if (!ec) {
        fs::copy_symlink(link, root / "link-copy", ec);
        assert(!ec);
        assert(fs::read_symlink(root / "link-copy", ec) == fs::path("top.txt") && !ec);
        fs::copy(src, root / "links-skipped", O::recursive | O::skip_symlinks, ec);
        assert(!ec);
        assert(!fs::is_symlink(root / "links-skipped" / "link", ec));
        fs::copy(src, root / "links-preserved", O::recursive | O::copy_symlinks, ec);
        assert(!ec);
        assert(fs::read_symlink(root / "links-preserved" / "link", ec) == fs::path("top.txt") && !ec);
    }
    fs::create_directory_symlink(fs::path(".."), src / "nested" / "loop", ec);
    if (!ec) {
        fs::copy(src, root / "loop-destination", O::recursive, ec);
        assert(ec && ec.value() == CX_ELOOP);
    }
}
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    OwnedFilesystemRoot fixture(argv[1]);
    if (!fixture.create()) return 2;
    filesystem_copy_tree_owned_unit(fixture.root);
    std::error_code code;
    const auto count = std::filesystem::remove_all(fixture.root, code);
    return code || count == std::uintmax_t(-1) ? 3 : 0;
}
