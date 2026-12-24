// SPDX-License-Identifier: Apache-2.0
#include "../src/interpreter/repl.hpp"
#include <cassert>

using namespace cxc::interpret;

int main() {
    Session session;
    auto value = [&](std::string_view source) {
        auto result = session.submit(source);
        assert(result && result->has_value);
        return signed_value(result->value);
    };
    auto fails = [&](std::string_view source, ErrorCode code) {
        auto result = session.submit(source);
        assert(!result && result.error.code == code);
    };

    assert(session.submit("constexpr int count = 3;"));
    assert(session.submit("int values[count] = {2, 4,};"));
    assert(session.arrays().at("values").elements.size() == 3);
    assert(value("values[0] + values[1] + values[2]") == 6);
    assert(session.submit("int i = 1;"));
    assert(session.submit("values[i] += 3;"));
    assert(session.submit("++values[i];"));
    assert(session.submit("values[0]--;"));
    assert(value("values[0] + values[1]") == 9);
    assert(value("false && values[40]") == 0);
    assert(value("true ? values[1] : values[-1]") == 8);
    assert(session.submit("int get(int n) { return values[n]; }"));
    assert(value("get(1)") == 8);
    assert(session.submit("int shadow(int values) { return values[0]; }"));
    fails("shadow(2)", ErrorCode::type);
    fails("values[-1]", ErrorCode::bounds);
    fails("values[1.5]", ErrorCode::type);
    fails("values[1] = 1 / 0;", ErrorCode::division_by_zero);
    assert(value("values[1]") == 8);
    assert(session.submit("const int fixed[2]{9};"));
    fails("fixed[0] = 2;", ErrorCode::type);
    assert(value("fixed[1]") == 0);
    assert(session.submit("int scratch[2];"));
    fails("scratch[1]", ErrorCode::uninitialized);
    assert(session.submit("scratch[1] = 12;"));
    assert(value("scratch[1] + values[1]") == 20);
    fails("int bad[2] = {1, 2, 3};", ErrorCode::bounds);
    assert(!session.arrays().count("bad"));
    fails("int bad[1] = {1 / 0};", ErrorCode::division_by_zero);
    assert(!session.arrays().count("bad"));
    fails("int values = 0;", ErrorCode::type);
    fails("int invalid[0];", ErrorCode::limit);
    session.reset();
    assert(session.arrays().empty());
    return 0;
}
