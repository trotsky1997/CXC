// SPDX-License-Identifier: Apache-2.0
#include "../src/interpreter/repl.hpp"
#include <cassert>
#include <iostream>

using namespace cxc::interpret;

int main() {
    Session session;
    auto value = [&](std::string_view source) {
        auto result = session.submit(source);
        if (!result) std::cerr << source << ": " << result.error.message << '\n';
        assert(result && result->has_value);
        return signed_value(result->value);
    };
    auto fails = [&](std::string_view source, ErrorCode code) {
        auto result = session.submit(source);
        assert(!result && result.error.code == code);
    };
    assert(session.submit("int data[2] = {100, 200};"));
    assert(session.submit("int local_array(int n) { int data[1 + 3] = {n, n + 1}; int i = 0; for (i = 0; i < 4; ++i) { data[i] += i; } ++data[0]; data[1]--; { int data[2]{7, 9}; if (data[0] + data[1] != 16) return -1; } return data[0] + data[1] + data[2] + data[3]; }"));
    assert(value("local_array(3)") == 13);
    assert(value("local_array(8)") == 23);
    assert(value("data[0] + data[1]") == 300);
    assert(session.submit("int initialized() { int a[3] = {2, a[0] + 4, a[1] + 3}; return a[2]; }"));
    assert(value("initialized()") == 9);
    assert(session.submit("int recursive_array(int n) { int a[2]{n, n + 1}; if (n == 0) return a[1]; return a[0] + recursive_array(n - 1); }"));
    assert(value("recursive_array(4)") == 11);
    assert(session.submit("int fill() { int scratch[2]; scratch[0] = 7; scratch[1] = scratch[0] + 5; return scratch[1]; }"));
    assert(value("fill()") == 12);
    assert(session.submit("int unread() { int a[2]; return a[0]; }"));
    fails("unread()", ErrorCode::uninitialized);
    assert(session.submit("int bounds(int n) { int a[2] = {}; return a[n]; }"));
    fails("bounds(-1)", ErrorCode::bounds);
    fails("bounds(2)", ErrorCode::bounds);
    assert(session.submit("int readonly() { const int a[1] = {4}; a[0] = 5; return a[0]; }"));
    fails("readonly()", ErrorCode::type);
    assert(session.submit("int readonly_read() { const int a[2]{4}; return a[0]+a[1]; }"));
    assert(value("readonly_read()") == 4);
    assert(session.submit("int shadow() { int data = 42; return data[0]; }"));
    fails("shadow()", ErrorCode::type);
    assert(session.submit("int reference_array() { int a[2] = {}; int& r = a; return r; }"));
    fails("reference_array()", ErrorCode::type);
    fails("int dynamic(int n) { int a[n]; return 0; }", ErrorCode::type);
    fails("int overflow() { int a[1] = {1,2}; return 0; }", ErrorCode::bounds);
    fails("int empty_extent() { int a[0]; return 0; }", ErrorCode::limit);
    assert(!session.arrays().contains("scratch"));
}
