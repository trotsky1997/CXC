// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    FILE* file = std::fopen(argv[1], "w+b");
    if (!file) return 3;
    const char input[] = {'a', '\0', 'b', '\n', 'x', 'y', 'z'};
    auto write = cxstdio::write_span(file, input, sizeof(input));
    expect(write.status == cxstdio::line_status::complete && write.written == sizeof(input));
    expect(std::fseek(file, 0, SEEK_SET) == 0);
    char buffer[4]{'#','#','#','#'};
    auto line = cxstdio::read_line(file, buffer, 1);
    expect(line.status == cxstdio::line_status::prefix && line.written == 0 && buffer[0] == 0 && std::ftell(file) == 0);
    line = cxstdio::read_line(file, buffer, sizeof(buffer));
    expect(line.status == cxstdio::line_status::prefix && line.written == 3);
    expect(buffer[0] == 'a' && buffer[1] == 0 && buffer[2] == 'b' && buffer[3] == 0);
    line = cxstdio::read_line(file, buffer, sizeof(buffer));
    expect(line.status == cxstdio::line_status::complete && line.written == 1 && buffer[0] == '\n' && buffer[1] == 0);
    line = cxstdio::read_line(file, buffer, sizeof(buffer));
    expect(line.status == cxstdio::line_status::prefix && line.written == 3);
    line = cxstdio::read_line(file, buffer, sizeof(buffer));
    expect(line.status == cxstdio::line_status::eof && line.written == 0 && buffer[0] == 0);
    expect(std::fseek(file, 4, SEEK_SET) == 0);
    char roomy[8]{};
    line = cxstdio::read_line(file, roomy, sizeof(roomy));
    expect(line.status == cxstdio::line_status::eof && line.written == 3 && roomy[3] == 0);
    expect(std::fseek(file, 0, SEEK_SET) == 0);
    char* owned = nullptr;
    __SIZE_TYPE__ capacity = 999; // A null buffer ignores the advertised capacity.
    expect(::getline(&owned, &capacity, file) == 4);
    expect(owned && capacity >= 5 && owned[0] == 'a' && owned[1] == 0 &&
           owned[2] == 'b' && owned[3] == '\n' && owned[4] == 0);
    errno = 17;
    expect(::getline(&owned, &capacity, file) == 3 && owned[0] == 'x' && owned[3] == 0 && errno == 17);
    expect(::getline(&owned, &capacity, file) == -1 && std::feof(file) && errno == 17);
    expect(std::fseek(file, 0, SEEK_SET) == 0);
    expect(::getdelim(&owned, &capacity, '\0', file) == 2 && owned[0] == 'a' && owned[1] == 0 && owned[2] == 0);
    expect(::getdelim(&owned, &capacity, '\n', file) == 2 && owned[0] == 'b' && owned[1] == '\n');
    expect(std::fclose(file) == 0);

    file = std::fopen(argv[1], "w+b");
    if (!file) { std::free(owned); return 4; }
    for (unsigned i = 0; i < 257; ++i) expect(std::fputc(i == 4 ? 0 : 'a', file) != EOF);
    expect(std::fputc('\n', file) != EOF && std::fseek(file, 0, SEEK_SET) == 0);
    expect(::getline(&owned, &capacity, file) == 258 && capacity >= 259);
    expect(owned[0] == 'a' && owned[4] == 0 && owned[257] == '\n' && owned[258] == 0);
    errno = 0;
    expect(::getline(nullptr, &capacity, file) == -1 && errno == EINVAL);
    errno = 0;
    expect(cxstdio::read_line(file, buffer, 0).status == cxstdio::line_status::io_error && errno == EINVAL);
    expect(cxstdio::write_span(file, nullptr, 0).status == cxstdio::line_status::complete);
    expect(std::fclose(file) == 0);

    file = std::fopen(argv[1], "rb");
    if (!file) { std::free(owned); return 5; }
    write = cxstdio::write_span(file, "no", 2);
    expect(write.status == cxstdio::line_status::io_error && write.written == 0 && std::ferror(file));
    expect(std::fclose(file) == 0);
    file = std::fopen(argv[1], "wb");
    if (!file) { std::free(owned); return 6; }
    line = cxstdio::read_line(file, buffer, sizeof(buffer));
    expect(line.status == cxstdio::line_status::io_error && line.written == 0 && buffer[0] == 0 && std::ferror(file));
    expect(::getline(&owned, &capacity, file) == -1 && owned[0] == 0);
    expect(std::fclose(file) == 0);
    std::free(owned);
    errno = 0;
    expect(cxstdio::read_line(nullptr, buffer, sizeof(buffer)).status == cxstdio::line_status::io_error && errno == EBADF);
    return finish();
}
