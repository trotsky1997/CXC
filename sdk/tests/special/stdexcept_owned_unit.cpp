// SPDX-License-Identifier: Apache-2.0
#include <stdexcept>
#include <system_error>
#include <filesystem>
#include <format>
#include <optional>
#include <type_traits>
#include "runtime_ieee_test.hpp"
static_assert(std::is_base_of_v<std::exception,std::logic_error>);
static_assert(std::is_base_of_v<std::logic_error,std::out_of_range>);
static_assert(std::is_base_of_v<std::runtime_error,std::system_error>);
static_assert(std::is_base_of_v<std::runtime_error,std::format_error>);
static_assert(std::is_nothrow_copy_constructible_v<std::runtime_error>);
static_assert(std::is_nothrow_copy_assignable_v<std::logic_error>);
static_assert(std::is_nothrow_copy_constructible_v<std::filesystem::filesystem_error>);
int main(){
    std::optional<std::runtime_error> saved;
    const char* shared_text=nullptr;
    {
        std::string source="retained message";
        std::runtime_error original(source);
        saved.emplace(original);shared_text=original.what();
        source[0]='X';
        runtime_unit::expect(std::string_view(saved->what())=="retained message");
        runtime_unit::expect(saved->what()==shared_text);
    }
    runtime_unit::expect(std::string_view(saved->what())=="retained message");
    std::runtime_error assigned("old");assigned=*saved;
    saved.reset();runtime_unit::expect(assigned.what()==shared_text);
    std::invalid_argument invalid("argument");
    std::domain_error domain("domain");
    std::length_error length("length");
    std::out_of_range bounds("bounds");
    std::range_error range("range");
    std::overflow_error overflow("overflow");
    std::underflow_error underflow("underflow");
    runtime_unit::expect(std::string_view(invalid.what())=="argument"&&std::string_view(domain.what())=="domain");
    runtime_unit::expect(std::string_view(length.what())=="length"&&std::string_view(bounds.what())=="bounds");
    runtime_unit::expect(std::string_view(range.what())=="range"&&std::string_view(overflow.what())=="overflow"&&std::string_view(underflow.what())=="underflow");
    std::filesystem::filesystem_error first("copy",std::filesystem::path("source"),std::filesystem::path("destination"),std::make_error_code(std::errc::permission_denied));
    auto copied=first;first=std::filesystem::filesystem_error("empty",{});
    runtime_unit::expect(copied.path1()=="source"&&copied.path2()=="destination"&&copied.code()==std::errc::permission_denied);
#if defined(__cpp_exceptions)
    bool caught=false;
    try {throw std::out_of_range("bounds");}catch(const std::logic_error& error){caught=std::string_view(error.what())=="bounds";}
    runtime_unit::expect(caught);
#endif
    return runtime_unit::finish();
}
