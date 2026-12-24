// SPDX-License-Identifier: Apache-2.0
#include <any>
#include <format>
#include <linalg>
#include <exception>
#include <cx/freestanding.hpp>

[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    if (argv[1][0] == 'a') { std::any value = 7; (void)std::any_cast<long>(value); }
    if (argv[1][0] == 'f') (void)std::format(std::runtime_format("{"), 1);
    if (argv[1][0] == 'd') (void)std::format(std::runtime_format("{:>{}}"), "x", -1);
    if (argv[1][0] == 's') {
        int first[]{1,2}, second[]{9};
        std::mdspan<const int, std::extents<std::size_t,2>> source(first);
        std::mdspan<int, std::extents<std::size_t,1>> destination(second);
        std::linalg::copy(source,destination);
    }
    return 2;
}
