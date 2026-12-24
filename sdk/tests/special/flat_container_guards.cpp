// SPDX-License-Identifier: Apache-2.0
#include <flat_map>
#include <flat_set>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    switch (argv[1][0]) {
    case 's': { std::flat_set<int> invalid(std::sorted_unique, std::vector<int>{2, 1}); break; }
    case 'd': { std::flat_set<int> invalid(std::sorted_unique, {1, 1}); break; }
    case 'p': { std::flat_map<int, int> invalid(std::vector<int>{1, 2}, std::vector<int>{10}); break; }
    case 'm': {
        std::flat_map<int, int> invalid(std::sorted_unique, std::vector<int>{1, 1}, std::vector<int>{10, 11}); break;
    }
    case 'o': {
        std::flat_map<int, int> invalid(std::sorted_unique, std::vector<int>{2, 1}, std::vector<int>{20, 10}); break;
    }
    case 'r': { std::flat_set<int> value{1}; value.replace(std::vector<int>{3, 2}); break; }
    case 'v': {
        std::flat_map<int, int> value{{1, 10}};
        value.replace(std::vector<int>{2}, std::vector<int>{20, 30}); break;
    }
    case 'a': { std::flat_map<int, int> value{{1, 10}}; static_cast<void>(value.at(2)); break; }
    case 'i': { std::flat_set<int> value{0}; value.insert(std::sorted_unique, {1, 1}); break; }
    case 'j': { std::flat_map<int, int> value{{0, 0}}; value.insert(std::sorted_unique, {{2, 20}, {1, 10}}); break; }
    }
    return 2;
}
