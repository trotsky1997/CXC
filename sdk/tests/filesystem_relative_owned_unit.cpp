// SPDX-License-Identifier: Apache-2.0
#include <filesystem>
#include <cassert>
#include <string>

namespace {

void test_posix_spelling() {
    using cx::filesystem::lexically_normal;
    using cx::filesystem::lexically_proximate;
    using cx::filesystem::lexically_relative;
    constexpr auto posix = cx::filesystem::path_spelling::posix;

    // Normalization: dot, dotdot, trailing slashes, and root clamping.
    assert(lexically_normal("", posix) == "");
    assert(lexically_normal(".", posix) == ".");
    assert(lexically_normal("./", posix) == ".");
    assert(lexically_normal("./.", posix) == ".");
    assert(lexically_normal("a/.", posix) == "a/");
    assert(lexically_normal("a/./", posix) == "a/");
    assert(lexically_normal("a/./b", posix) == "a/b");
    assert(lexically_normal("a/b/..", posix) == "a/");
    assert(lexically_normal("a/b/../", posix) == "a/");
    assert(lexically_normal("a/..", posix) == ".");
    assert(lexically_normal("a/../", posix) == ".");
    assert(lexically_normal("a/b/../..", posix) == ".");
    assert(lexically_normal("..", posix) == "..");
    assert(lexically_normal("../", posix) == "..");
    assert(lexically_normal("../..", posix) == "../..");
    assert(lexically_normal("../../", posix) == "../..");
    assert(lexically_normal("../a/..", posix) == "..");
    assert(lexically_normal("../.", posix) == "..");
    assert(lexically_normal("../a/.", posix) == "../a/");
    assert(lexically_normal("/", posix) == "/");
    assert(lexically_normal("/.", posix) == "/");
    assert(lexically_normal("/..", posix) == "/");
    assert(lexically_normal("/../a", posix) == "/a");
    assert(lexically_normal("/a/..", posix) == "/");
    assert(lexically_normal("/a/b/..", posix) == "/a/");
    assert(lexically_normal("a//b///c", posix) == "a/b/c");

    // Relative & proximate: basic hierarchy.
    assert(lexically_relative("/a/d", "/a/b/c", posix) == "../../d");
    assert(lexically_relative("/a/b/c", "/a/d", posix) == "../b/c");
    assert(lexically_relative("a/b/c", "a", posix) == "b/c");
    assert(lexically_relative("a/b/c", "a/b/c", posix) == ".");
    assert(lexically_relative("/", "/", posix) == ".");
    assert(lexically_relative("/", "/a/b", posix) == "../..");
    assert(lexically_relative("/a", "/", posix) == "a");
    assert(lexically_relative("", "", posix) == ".");
    assert(lexically_relative("", "a", posix) == "..");
    assert(lexically_relative("a", "", posix) == "a");

    // Root-dir compatibility.
    assert(lexically_relative("/a", "b", posix) == "");
    assert(lexically_relative("a", "/b", posix) == "");
    assert(lexically_proximate("/a", "b", posix) == "/a");
    assert(lexically_proximate("a", "/b", posix) == "a");

    // Trailing slashes and dot/dotdot cases.
    assert(lexically_relative("a/b/", "a/b", posix) == ".");
    assert(lexically_relative("a/b", "a/b/", posix) == ".");
    assert(lexically_relative("a/b/", "a/b/", posix) == ".");
    assert(lexically_relative("a/b/c/", "a/b/", posix) == "c/");
    assert(lexically_relative("a/b/c/", "a/b", posix) == "c/");
    assert(lexically_relative("a/", "a/b", posix) == "../");
    assert(lexically_relative("a/b", "a/b/.", posix) == ".");
    assert(lexically_relative("a/b/c", "a/b/.", posix) == "c");
    assert(lexically_relative("a/.", "a", posix) == ".");
    assert(lexically_relative("a/./b", "a/c", posix) == ".././b");
    assert(lexically_relative("a/b", "a/b/c/..", posix) == ".");
    assert(lexically_relative("a/d", "a/b/c/..", posix) == "../d");
    assert(lexically_relative("a/b", "a/b/..", posix) == "");
    assert(lexically_proximate("a/b", "a/b/..", posix) == "a/b");
    assert(lexically_relative("a", "../b", posix) == "");
    assert(lexically_proximate("a", "../b", posix) == "a");
    assert(lexically_relative("../a", "../b", posix) == "../a");
    assert(lexically_relative("../a", "..", posix) == "a");
    assert(lexically_relative("..", "../b", posix) == "..");

    // POSIX treats ':' and '\\' as ordinary filename characters.
    assert(lexically_relative("C:\\a", "C:\\b", posix) == "../C:\\a");
    assert(lexically_relative("a\\b", "a/b", posix) == "../a\\b");
    assert(lexically_normal("a\\b/../c", posix) == "c");
}

void test_windows_spelling() {
    using cx::filesystem::lexically_normal;
    using cx::filesystem::lexically_proximate;
    using cx::filesystem::lexically_relative;
    constexpr auto win = cx::filesystem::path_spelling::windows;

    // Drive, UNC, and extended prefixes.
    assert(lexically_normal("C:/a/./b/../c", win) == "C:\\a\\c");
    assert(lexically_normal("C:/a/b/..", win) == "C:\\a\\");
    assert(lexically_normal("C:/..", win) == "C:\\");
    assert(lexically_normal("C:.", win) == "C:");
    assert(lexically_normal("C:a/..", win) == "C:");
    assert(lexically_normal("C:..", win) == "C:..");
    assert(lexically_normal("//server/share/../other", win) == "\\\\server\\other");
    assert(lexically_normal("a/b/..", win) == "a\\");
    assert(lexically_normal("../a/..", win) == "..");

    // Compatible drive / UNC roots with mixed separators.
    assert(lexically_relative("C:\\a\\d", "C:\\a\\b\\c", win) == "..\\..\\d");
    assert(lexically_relative("C:/a/d", "C:\\a\\b\\c", win) == "..\\..\\d");
    assert(lexically_relative("C:a\\b", "C:c", win) == "..\\a\\b");
    assert(lexically_relative("\\a\\b", "/a/c", win) == "..\\b");
    assert(lexically_relative("\\\\server\\share\\a", "//server/share/b", win) == "..\\a");
    assert(lexically_relative("\\\\?\\C:\\a\\b", "\\\\?\\C:\\a\\c", win) == "..\\b");
    assert(lexically_relative("\\\\?\\UNC\\srv\\sh\\a", "\\\\?\\UNC\\srv\\sh\\b", win) == "..\\a");
    assert(lexically_relative("C:\\a\\", "C:/a", win) == ".");
    assert(lexically_relative("C:\\a\\b\\", "C:\\a\\", win) == "b\\");

    // Incompatible root-name and root-directory cases.
    assert(lexically_relative("C:\\a", "D:\\a", win) == "");
    assert(lexically_proximate("C:\\a", "D:\\a", win) == "C:\\a");
    assert(lexically_relative("C:\\a", "c:\\a", win) == "");
    assert(lexically_proximate("C:\\a", "c:\\a", win) == "C:\\a");
    assert(lexically_relative("C:\\a", "C:b", win) == "");
    assert(lexically_proximate("C:\\a", "C:b", win) == "C:\\a");
    assert(lexically_relative("C:a", "C:\\b", win) == "");
    assert(lexically_relative("\\a", "b", win) == "");
    assert(lexically_proximate("\\a", "b", win) == "\\a");
    assert(lexically_relative("\\\\server1\\share\\a", "\\\\server2\\share\\a", win) == "");
    assert(lexically_relative("\\\\?\\C:\\a", "\\\\?\\D:\\a", win) == "");
}

void test_windows_wide_spelling() {
    using cx::filesystem::lexically_normal;
    using cx::filesystem::lexically_proximate;
    using cx::filesystem::lexically_relative;
    constexpr auto win = cx::filesystem::path_spelling::windows;

    assert(lexically_normal(L"C:/a/./b/..", win) == L"C:\\a\\");
    assert(lexically_relative(L"C:\\a\\b", L"C:/a/c", win) == L"..\\b");
    assert(lexically_relative(L"\\\\server\\s\\a", L"//server/s/b", win) == L"..\\a");
    assert(lexically_proximate(L"C:\\a", L"D:\\b", win) == L"C:\\a");
}

void test_native_path_api() {
    namespace fs = std::filesystem;
    using cx::filesystem::lexically_normal;
    using cx::filesystem::lexically_proximate;
    using cx::filesystem::lexically_relative;

#if defined(_WIN64) || defined(_WIN32)
    assert(lexically_normal(fs::path("C:/a/b/..")) == fs::path("C:\\a\\"));
    assert(lexically_relative(fs::path("C:\\a\\b"), fs::path("C:/a/c")) == fs::path("..\\b"));
    assert(lexically_proximate(fs::path("C:\\a"), fs::path("D:\\b")) == fs::path("C:\\a"));
#else
    assert(lexically_normal(fs::path("/a/./b/..")) == fs::path("/a/"));
    assert(lexically_relative(fs::path("/a/b/"), fs::path("/a/c")) == fs::path("../b/"));
    assert(lexically_relative(fs::path("/a/b"), fs::path("rel")) == fs::path());
    assert(lexically_proximate(fs::path("/a/b"), fs::path("rel")) == fs::path("/a/b"));
#endif
}

} // namespace

int main() {
    test_posix_spelling();
    test_windows_spelling();
    test_windows_wide_spelling();
    test_native_path_api();
    return 0;
}
