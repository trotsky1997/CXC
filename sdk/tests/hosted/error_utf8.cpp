#include <format>
#include <system_error>
struct cat : std::error_category {
    const char* name() const noexcept override { return "u"; }
    std::string message(int) const override { return "\xf0\x9f\x8c\x8a.\xe2\x82!\xff"; }
};
int main() {
    cat category;
    std::error_code ec(1,category);
    auto msg=std::format("{:s}",ec);
    if (msg!="\xf0\x9f\x8c\x8a.\xef\xbf\xbd!\xef\xbf\xbd") return 1;
    if (std::format(L"{:s}",ec)!=L"\U0001f30a.\ufffd!\ufffd") return 2;
}
