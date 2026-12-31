// SPDX-License-Identifier: Apache-2.0
// CX NativeIncrementalCache constructs the parent path and the receipt
// before taking one of several exits with the same local path alive.
#include <filesystem>

using Path = std::filesystem::path;
static int count;
struct Cache {
    Path root, receipt;
    Cache(const Path& project, int mode) : root(project) {
        const auto parent = root / "native-incremental";
        receipt = parent / "receipt.json";
        if (mode == 0) return;
        if (mode == 1) return;
        if (mode == 2) return;
        if (mode == 3) throw 91;
    }
    ~Cache() { ++count; }
};

int main() {
    Path project("a/project/with/a/long/path");
    for (int mode = 0; mode != 5; ++mode) {
        count = 0;
        try {
            Cache cache(project, mode);
            if (cache.root != project || cache.receipt != project / "native-incremental/receipt.json") return 11;
            throw 92;
        } catch (int code) {
            if (code != (mode == 3 ? 91 : 92)) return 20 + mode;
        }
        if (count != (mode == 3 ? 0 : 1)) return 30 + mode;
    }
    return 42;
}
