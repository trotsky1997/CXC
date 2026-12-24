#include "punctuator_columns.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {
using namespace cxc::gpu_compile;
using K = PunctuatorKind;

struct Case {
    const char* text;
    std::uint8_t length;
    K kind;
};

bool check(const std::string& source, std::size_t offset,
           std::uint8_t length, K kind) {
    const auto columns = punctuator_columns(source);
    if (offset >= columns.size()) {
        std::cerr << "Missing column at " << offset << '\n';
        return false;
    }
    const auto actual = columns[offset];
    if (actual.length != length || actual.kind != kind) {
        std::cerr << "Unexpected candidate at " << offset << " in " << source
                  << ", length " << static_cast<unsigned>(actual.length)
                  << ", kind " << static_cast<unsigned>(actual.kind) << '\n';
        return false;
    }
    return true;
}

bool check_cases() {
    const Case cases[] = {
        {"{", 1, K::punctuator}, {"}", 1, K::punctuator},
        {"[", 1, K::punctuator}, {"]", 1, K::punctuator},
        {"(", 1, K::punctuator}, {")", 1, K::punctuator},
        {";", 1, K::punctuator}, {":", 1, K::punctuator},
        {".", 1, K::punctuator}, {"?", 1, K::punctuator},
        {"~", 1, K::punctuator}, {"!", 1, K::punctuator},
        {"+", 1, K::punctuator}, {"-", 1, K::punctuator},
        {"*", 1, K::punctuator}, {"/", 1, K::punctuator},
        {"%", 1, K::punctuator}, {"^", 1, K::punctuator},
        {"&", 1, K::punctuator}, {"|", 1, K::punctuator},
        {"=", 1, K::punctuator}, {"<", 1, K::punctuator},
        {">", 1, K::punctuator}, {",", 1, K::punctuator},
        {"#", 1, K::punctuator},
        {"::", 2, K::punctuator}, {".*", 2, K::punctuator},
        {"->", 2, K::punctuator}, {"->*", 3, K::punctuator},
        {"...", 3, K::punctuator}, {"++", 2, K::punctuator},
        {"--", 2, K::punctuator}, {"+=", 2, K::punctuator},
        {"-=", 2, K::punctuator}, {"*=", 2, K::punctuator},
        {"/=", 2, K::punctuator}, {"%=", 2, K::punctuator},
        {"^=", 2, K::punctuator}, {"&=", 2, K::punctuator},
        {"|=", 2, K::punctuator}, {"==", 2, K::punctuator},
        {"!=", 2, K::punctuator}, {"<=", 2, K::punctuator},
        {">=", 2, K::punctuator}, {"<=>", 3, K::punctuator},
        {"&&", 2, K::punctuator}, {"||", 2, K::punctuator},
        {"<<", 2, K::punctuator}, {">>", 2, K::punctuator},
        {"<<=", 3, K::punctuator}, {">>=", 3, K::punctuator},
        {"##", 2, K::punctuator}, {"<:", 2, K::punctuator},
        {":>", 2, K::punctuator}, {"<%", 2, K::punctuator},
        {"%>", 2, K::punctuator}, {"%:", 2, K::punctuator},
        {"%:%:", 4, K::punctuator},
        {"//", 2, K::line_comment_start}, {"/*", 2, K::block_comment_start},
        {"//text", 2, K::line_comment_start}, {"/*text", 2, K::block_comment_start},
        {"<::", 1, K::punctuator}, {"<::name", 1, K::punctuator},
        {"<:::", 2, K::punctuator}, {"<::>", 2, K::punctuator},
        {"..", 1, K::punctuator}, {"%:%", 2, K::punctuator},
        {"a", 0, K::none}, {"0", 0, K::none}, {" ", 0, K::none},
        {"\"", 0, K::none}, {"'", 0, K::none}, {"@", 0, K::none},
        {"\\", 0, K::none}, {"`", 0, K::none}
    };
    bool ok = true;
    for (const auto& item : cases)
        ok = check(item.text, 0, item.length, item.kind) && ok;
    return ok;
}

bool check_columns() {
    bool ok = true;
    const std::string source = "a>>=/*x*/%:%:";
    const Case expected[] = {
        {"", 0, K::none}, {"", 3, K::punctuator},
        {"", 2, K::punctuator}, {"", 1, K::punctuator},
        {"", 2, K::block_comment_start}, {"", 1, K::punctuator},
        {"", 0, K::none}, {"", 1, K::punctuator},
        {"", 1, K::punctuator}, {"", 4, K::punctuator},
        {"", 2, K::punctuator}, {"", 2, K::punctuator},
        {"", 1, K::punctuator}
    };
    for (std::size_t i = 0; i < source.size(); ++i)
        ok = check(source, i, expected[i].length, expected[i].kind) && ok;
    const std::string binary("\0\x80/", 3);
    ok = check(binary, 0, 0, K::none) && ok;
    ok = check(binary, 1, 0, K::none) && ok;
    ok = check(binary, 2, 1, K::punctuator) && ok;
    if (!punctuator_columns("").empty()) ok = false;
    const auto past_end = punctuator_candidate(nullptr, 0, 0);
    if (past_end.length != 0 || past_end.kind != K::none) ok = false;
    return ok;
}

#ifdef CXC_TEST_PUNCTUATOR_CUDA
bool check_gpu() {
    std::string source = "a>>=/*x*/%:%: <::name // ... ->* <=>";
    for (unsigned int i = 0; i < 256; ++i)
        source.push_back(static_cast<char>(i));
    const auto expected = punctuator_columns(source);
    const auto actual = punctuator_columns_gpu(source);
    if (!actual) {
        std::cerr << actual.error << '\n';
        return false;
    }
    if (actual.value.size() != expected.size()) return false;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (actual.value[i].length != expected[i].length ||
            actual.value[i].kind != expected[i].kind) {
            std::cerr << "GPU mismatch at " << i << '\n';
            return false;
        }
    }
    return true;
}
#endif

} // namespace

int main() {
    bool ok = check_cases();
    ok = check_columns() && ok;
#ifdef CXC_TEST_PUNCTUATOR_CUDA
    ok = check_gpu() && ok;
#endif
    if (!ok) return 1;
    std::cout << "Punctuator column tests passed\n";
    return 0;
}
