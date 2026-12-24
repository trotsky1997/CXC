// SPDX-License-Identifier: Apache-2.0
#include <list>
#include <forward_list>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    switch (argv[1][0]) {
    case 'l': { std::list<int> value; static_cast<void>(value.front()); break; }
    case 'b': { std::list<int> value; static_cast<void>(value.back()); break; }
    case 'p': { std::list<int> value; value.pop_front(); break; }
    case 'k': { std::list<int> value; value.pop_back(); break; }
    case 'e': { std::list<int> value{1}; value.erase(value.end()); break; }
    case 'd': { std::list<int> value{1}; auto iterator = value.begin(); --iterator; break; }
    case 'f': { std::forward_list<int> value; static_cast<void>(value.front()); break; }
    case 'o': { std::forward_list<int> value; value.pop_front(); break; }
    case 'a': { std::forward_list<int> value{1}; value.emplace_after(value.end(), 2); break; }
    case 'r': { std::forward_list<int> value; value.erase_after(value.before_begin()); break; }
    case 'i': { std::forward_list<int> value{1}; static_cast<void>(*value.before_begin()); break; }
    case 's': {
        std::list<int> value{1, 2, 3};
        value.splice(std::next(value.begin()), value, value.begin(), value.end()); break;
    }
    case 't': {
        std::forward_list<int> value{1, 2, 3};
        value.splice_after(std::next(value.begin()), value, value.before_begin(), value.end()); break;
    }
    }
    return 2;
}
