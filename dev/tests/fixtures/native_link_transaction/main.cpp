// SPDX-License-Identifier: Apache-2.0
#include "driver/native_link_transaction.h"
#include <cstdio>
#include <string>

using driver::NativeLinkTransactionFile;

static bool write_file(const std::string& path, const std::string& data) {
    auto* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    return std::fclose(f) == 0 && ok;
}
static bool equals_file(const std::string& path, const std::string& expected) {
    auto* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char bytes[64];
    const auto n = std::fread(bytes, 1, sizeof(bytes), f);
    const bool ok = !std::ferror(f) && std::feof(f);
    return std::fclose(f) == 0 && ok && std::string(bytes, n) == expected;
}

int main() {
    std::string error;
    const std::string changed("new\0bytes", 9);
    {
        NativeLinkTransactionFile executable, facts;
        if (!executable.prepare("image", error) || !facts.prepare("facts", error)) return 1;
        if (!write_file(executable.stage(), changed) || !executable.publish(error)) return 2;
        if (!equals_file("image", changed) || !equals_file("alias", "old")) return 3;
        // A missing second payload must roll the first publication back.
        if (facts.publish(error) || error.empty()) return 4;
    }
    if (!equals_file("image", "old") || !equals_file("facts", "old-facts")) return 5;
    {
        NativeLinkTransactionFile fresh;
        if (!fresh.prepare("absent", error) || !write_file(fresh.stage(), changed) ||
            !fresh.publish(error) || !equals_file("absent", changed)) return 6;
    }
    {
        NativeLinkTransactionFile first, second;
        if (!first.prepare("pair/first", error) || !second.prepare("pair/second", error)) return 7;
        if (!write_file(first.stage(), changed) || !write_file(second.stage(), "final") ||
            !first.publish(error) || !second.publish(error)) return 8;
        first.commit();
        second.commit();
    }
    if (!equals_file("pair/first", changed) || !equals_file("pair/second", "final")) return 9;
    for (const char* name : {"pair", "link", "dangling", "fifo", "missing/child"}) {
        NativeLinkTransactionFile invalid;
        if (invalid.prepare(name, error)) return 10;
    }
    {
        NativeLinkTransactionFile fresh;
        if (!fresh.prepare("appeared", error) || !write_file(fresh.stage(), changed) ||
            !write_file("appeared", "other") || fresh.publish(error)) return 11;
    }
    if (!equals_file("appeared", "other")) return 12;
    return 42;
}
