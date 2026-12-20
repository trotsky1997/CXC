#include <system_error>
#include <format>
struct cat : std::error_category {
    const char* name() const noexcept override { return "cx"; }
    std::string message(int n) const override {
        return n<0 ? "x\nz" : "ok";
    }
};
static_assert(__cpp_lib_format_error_code==202606L);
static_assert(std::formattable<std::error_code,char>);
int main() {
    cat category;
    std::error_code ec(-2,category);
    if (std::format("{} {:?} {:s} {:?s}",ec,ec,ec,ec)!="cx:-2 \"cx:-2\" x\nz \"x\\nz\"") return 1;
    if (std::format("{:*>8}",ec)!="***cx:-2" || std::format("{:^{}?s}",ec,8)!=" \"x\\nz\" ") return 2;
    if (std::format(L"{} {:?}",ec,ec)!=L"cx:-2 \"cx:-2\"") return 3;
    if (std::format("{}",std::array{ec})!="[\"cx:-2\"]") return 4;
}
