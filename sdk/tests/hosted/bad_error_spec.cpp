#include <format>
#include <system_error>
auto s=std::format("{:s?}",std::error_code());
