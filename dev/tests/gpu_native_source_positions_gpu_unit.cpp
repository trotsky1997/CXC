#include "../src/gpu_compile/native_source_positions_gpu.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

// Link native_source_positions_gpu.cpp and the existing UTF-8 stage implementation.
// The line-index CPU stage is inline. Define CXC_TEST_NATIVE_POSITIONS_CUDA
// to additionally exercise both GPU stages when the CUDA backend is linked.

namespace {
using namespace cxc::gpu_compile;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void expect_position(const NativeSourcePositions& index, std::size_t offset,
                     std::size_t line, std::size_t byte, std::size_t utf16) {
    const auto result = index.position_at(offset);
    require(static_cast<bool>(result), "position query failed");
    require(result.value.offset == offset && result.value.line == line &&
            result.value.byte_column == byte && result.value.utf16_column == utf16,
            "unexpected source position");
}

NativeSourcePositions make_index(const std::string& source, NativeSourceOptions options = {}) {
    const auto lines = source_line_index_cpu(source);
    const auto columns = utf8_columns_cpu(source);
    auto result = NativeSourcePositions::from_stages(source, lines, columns, options);
    require(static_cast<bool>(result), "index construction failed");
    return result.value;
}

void test_empty_and_endings() {
    const auto empty = make_index("");
    expect_position(empty, 0, 1, 1, 1);
    require(!empty.position_at(1), "past EOF accepted");

    const auto index = make_index("a\r\nb\rc\n");
    expect_position(index, 0, 1, 1, 1);
    expect_position(index, 1, 1, 2, 2);
    expect_position(index, 2, 1, 3, 2);
    expect_position(index, 3, 2, 1, 1);
    expect_position(index, 4, 2, 2, 2);
    expect_position(index, 5, 3, 1, 1);
    expect_position(index, 6, 3, 2, 2);
    expect_position(index, 7, 4, 1, 1);
    expect_position(index, 1, 1, 2, 2);
    require(index.lines().size() == 4, "missing final empty line");
    const auto no_break = make_index("abc");
    expect_position(no_break, 3, 1, 4, 4);
}

void test_unicode_and_ownership() {
    // ASCII, two-byte scalar, three-byte scalar, supplementary scalar, ASCII.
    std::string source = "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80Z";
    auto result = NativeSourcePositions::build_cpu(source);
    require(static_cast<bool>(result), "CPU construction failed");
    source.assign("changed");
    const auto& index = result.value;
    expect_position(index, 0, 1, 1, 1);
    expect_position(index, 1, 1, 2, 2);
    expect_position(index, 2, 1, 3, 2);
    for (std::size_t i = 3; i < 6; ++i) expect_position(index, i, 1, i + 1, 3);
    for (std::size_t i = 6; i < 10; ++i) expect_position(index, i, 1, i + 1, 4);
    expect_position(index, 10, 1, 11, 6);
    expect_position(index, 11, 1, 12, 7);

    const auto invalid = make_index(std::string("\xf0\x80\x80\x80", 4) + "\n");
    for (std::size_t i = 0; i <= 4; ++i) expect_position(invalid, i, 1, i + 1, i + 1);
    expect_position(invalid, 5, 2, 1, 1);
    const auto nul = make_index(std::string("a\0b", 3));
    expect_position(nul, 3, 1, 4, 4);
}

void test_bom_and_boundaries() {
    const std::string source = "\xef\xbb\xbf" "x\r\ny";
    NativeSourceOptions options;
    options.begin_offset = 3;
    const auto index = make_index(source, options);
    require(!index.position_at(2), "BOM offset accepted");
    expect_position(index, 3, 1, 1, 1);
    expect_position(index, 4, 1, 2, 2);
    expect_position(index, 5, 1, 3, 2);
    expect_position(index, 6, 2, 1, 1);
    expect_position(index, 7, 2, 2, 2);
    const auto bom_only = make_index("\xef\xbb\xbf", options);
    expect_position(bom_only, 3, 1, 1, 1);
    options.begin_offset = 1;
    require(!NativeSourcePositions::build_cpu(source, options), "invalid begin accepted");
    options.begin_offset = 3;
    require(!NativeSourcePositions::build_cpu("abc", options), "missing BOM accepted");
    options.begin_offset = 0;
    options.phase = NativeSourcePhase::translated;
    require(!NativeSourcePositions::build_cpu("a\\\nb", options), "translated phase accepted");
}

void test_stage_errors() {
    const std::string source = "a\r\nb";
    auto lines = source_line_index_cpu(source);
    auto columns = utf8_columns_cpu(source);
    require(static_cast<bool>(columns), "UTF-8 stage failed");
    auto failed = lines;
    failed.error = "stage unavailable";
    require(!NativeSourcePositions::from_stages(source, failed, columns), "failed stage accepted");
    auto bad_lines = lines;
    bad_lines.value[0].next = 2;
    require(!NativeSourcePositions::from_stages(source, bad_lines, columns), "bad line accepted");
    auto bad_columns = columns;
    bad_columns.value.columns[2] = 99;
    require(!NativeSourcePositions::from_stages(source, lines, bad_columns), "bad column accepted");
    bad_columns = columns;
    bad_columns.value.flags.pop_back();
    require(!NativeSourcePositions::from_stages(source, lines, bad_columns), "short flags accepted");
    bad_columns = columns;
    bad_columns.error = "device failure";
    require(!NativeSourcePositions::from_stages(source, lines, bad_columns), "failed columns accepted");
}

#ifdef CXC_TEST_NATIVE_POSITIONS_CUDA
void test_gpu_queries() {
    const std::string source = std::string(255, 'a') + "\r\n\xf0\x9f\x98\x80\n";
    const auto lines = source_line_index_gpu(source);
    const auto columns = utf8_columns_gpu(source);
    require(static_cast<bool>(lines), "GPU line stage failed");
    require(static_cast<bool>(columns), "GPU column stage failed");
    auto result = NativeSourcePositions::from_stages(source, lines, columns);
    require(static_cast<bool>(result), "GPU index construction failed");
    require(result.used == Device::gpu, "GPU provenance lost");
    const auto cpu = make_index(source);
    for (std::size_t i = 0; i <= source.size(); ++i) {
        const auto a = cpu.position_at(i);
        const auto b = result.value.position_at(i);
        require(static_cast<bool>(a) && static_cast<bool>(b), "query failed");
        require(a.value.line == b.value.line && a.value.byte_column == b.value.byte_column &&
                a.value.utf16_column == b.value.utf16_column, "GPU position mismatch");
    }
    expect_position(result.value, 256, 1, 257, 256);
    expect_position(result.value, 257, 2, 1, 1);
    expect_position(result.value, 261, 2, 5, 3);
    expect_position(result.value, 262, 3, 1, 1);
}
#endif
} // namespace

int main() {
    try {
        test_empty_and_endings();
        test_unicode_and_ownership();
        test_bom_and_boundaries();
        test_stage_errors();
#ifdef CXC_TEST_NATIVE_POSITIONS_CUDA
        test_gpu_queries();
#endif
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
