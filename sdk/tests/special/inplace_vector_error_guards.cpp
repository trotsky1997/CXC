// SPDX-License-Identifier: Apache-2.0
#include <inplace_vector>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    switch (argv[1][0]) {
    case 'p': { std::inplace_vector<int, 1> value{1}; value.push_back(2); break; }
    case 'e': { std::inplace_vector<int, 1> value{1}; value.emplace_back(2); break; }
    case 'i': { std::inplace_vector<int, 2> value{1}; value.insert(value.begin(), 2, 3); break; }
    case 'r': { std::inplace_vector<int, 1> value; value.resize(2); break; }
    case 'c': { std::inplace_vector<int, 1>::reserve(2); break; }
    case 'o': { std::inplace_vector<int, 1> value; value.pop_back(); break; }
    case 'f': { std::inplace_vector<int, 1> value; static_cast<void>(value.front()); break; }
    case 'a': { std::inplace_vector<int, 1> value{1}; static_cast<void>(value.at(1)); break; }
    case 'x': { std::inplace_vector<int, 1> value{1}; static_cast<void>(value[1]); break; }
    case 'd': { std::inplace_vector<int, 1> value{1}; value.erase(value.end()); break; }
    case 'v': { std::inplace_vector<int, 2> value{1}; int foreign = 0; value.insert(&foreign, 2); break; }
    case 'b': { std::inplace_vector<int, 2> value{1, 2}; value.erase(value.end(), value.begin()); break; }
    case 'z': { std::inplace_vector<int, 0> value; value.push_back(1); break; }
    case 'n': { std::inplace_vector<int, 1> value{1}; value.unchecked_emplace_back(2); break; }
    case 'h': { std::optional<int&> empty; static_cast<void>(empty.value()); break; }
    }
    return 2;
}
