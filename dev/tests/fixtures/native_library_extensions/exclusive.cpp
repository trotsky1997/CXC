// SPDX-License-Identifier: Apache-2.0
#include <version>
#if !defined(__cpp_lib_ios_noreplace) || __cpp_lib_ios_noreplace != 202207L
#error "version failed to advertise C++23 exclusive file creation"
#endif
#include <fstream>
#include <cstdio>
#include <cerrno>
#include <string>

int main() {
    const char* name = "created.bin";
    const char payload[] = {'x', '\0', 'y'};
    {
        std::ofstream out(name, std::ios::noreplace | std::ios::binary);
        if (!out.is_open()) return 1;
        out.write(payload, 3);
        out.close();
        if (out.fail()) return 2;
    }
    {
        std::ofstream collision(name, std::ios::trunc | std::ios::noreplace);
        if (collision.is_open() || !collision.fail()) return 3;
        std::ofstream invalid("append.bin", std::ios::app | std::ios::noreplace);
        if (invalid.is_open() || !invalid.fail()) return 4;
        // The harness creates a dangling symlink to a nonexistent file.
        std::ofstream linked("dangling.bin", std::ios::noreplace);
        if (linked.is_open() || !linked.fail()) return 13;
        std::fstream update("update.bin", std::ios::in | std::ios::out | std::ios::trunc |
                           std::ios::binary | std::ios::noreplace);
        if (!update.is_open()) return 5;
        update << "update";
        update.close();
        if (update.fail()) return 6;
    }
    std::ifstream in(name, std::ios::binary);
    char bytes[3]{};
    in.read(bytes, 3);
    if (in.fail() || in.gcount() != 3 || bytes[0] != 'x' || bytes[1] != 0 || bytes[2] != 'y') return 7;
    in.close();
    std::FILE* file = std::fopen(name, "rb");
    if (!file || ::fseeko(file, -1, SEEK_END) != 0 || ::ftello(file) != 2) return 8;
    if (std::fread(bytes, 1, 1, file) != 1 || bytes[0] != 'y' || ::ftello(file) != 3) return 9;
    // A 64-bit position beyond EOF need not extend the actual file.
    const long high = (1L << 33) + 7;
    if (::fseeko(file, high, SEEK_SET) || ::ftello(file) != high || std::fclose(file)) return 10;
    if (std::rename(name, "moved.bin") != 0) return 11;
    errno = 0;
    if (std::rename(name, "moved.bin") != -1 || errno != ENOENT) return 12;
    return 42;
}
