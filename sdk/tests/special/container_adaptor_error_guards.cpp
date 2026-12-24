// SPDX-License-Identifier: Apache-2.0
#include <stack>
#include <queue>
#include <exception>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    switch (argv[1][0]) {
    case 's': { std::stack<int> values; static_cast<void>(values.top()); break; }
    case 'p': { std::stack<int> values; values.pop(); break; }
    case 'f': { std::queue<int> values; static_cast<void>(values.front()); break; }
    case 'b': { std::queue<int> values; static_cast<void>(values.back()); break; }
    case 'q': { std::queue<int> values; values.pop(); break; }
    case 't': { std::priority_queue<int> values; static_cast<void>(values.top()); break; }
    case 'h': { std::priority_queue<int> values; values.pop(); break; }
    }
    return 2;
}
