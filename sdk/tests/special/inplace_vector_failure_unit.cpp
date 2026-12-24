// SPDX-License-Identifier: Apache-2.0
#include <inplace_vector>
#include "inplace_vector_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
using inplace_unit::tracked;
int main() {
#if defined(__cpp_exceptions)
    {
        std::inplace_vector<tracked, 8> values;
        values.emplace_back(1); values.emplace_back(2);
        tracked::constructions_before_throw = 0;
        bool caught = false;
        try { values.emplace_back(3); } catch (int code) { caught = code == 11; }
        expect(caught && values.size() == 2 && tracked::live == 2);
        caught = false;
        try { values.emplace(values.begin(), 9); } catch (int code) { caught = code == 11; }
        expect(caught && values[0].value == 1 && values[1].value == 2 && tracked::live == 2);
        tracked::constructions_before_throw = 1;
        caught = false;
        try { values.resize(5); } catch (int code) { caught = code == 11; }
        tracked::constructions_before_throw = -1;
        expect(caught && values.size() == 2 && values.back().value == 2 && tracked::live == 2);
        tracked::copies_before_throw = 1;
        caught = false;
        try { auto copy = values; static_cast<void>(copy); } catch (int code) { caught = code == 12; }
        tracked::copies_before_throw = -1;
        expect(caught && values.size() == 2 && tracked::live == 2);
        tracked additions[]{tracked(3), tracked(4), tracked(5)};
        tracked::copies_before_throw = 1;
        caught = false;
        try { values.insert(values.begin() + 1, additions, additions + 3); } catch (int code) { caught = code == 12; }
        tracked::copies_before_throw = -1;
        expect(caught && values.size() == 2 && values[0].value == 1 && values[1].value == 2 && tracked::live == 5);
        tracked::copies_before_throw = 1;
        caught = false;
        try { values.append_range(additions); } catch (int code) { caught = code == 12; }
        tracked::copies_before_throw = -1;
        expect(caught && values.size() == 2 && tracked::live == 5);
        tracked::copies_before_throw = 1;
        caught = false;
        try { values.assign(additions, additions + 3); } catch (int code) { caught = code == 12; }
        tracked::copies_before_throw = -1;
        expect(caught && values.size() == 2 && values[0].value == 1 && tracked::live == 5);
    }
#else
    {
        std::inplace_vector<tracked, 3> values;
        values.emplace_back(1); values.emplace_back(2); values.emplace_back(3);
        expect(!values.try_emplace_back(4) && tracked::live == 3);
        values.erase(values.begin(), values.end());
        expect(values.empty() && tracked::live == 0);
    }
#endif
    expect(tracked::live == 0);
    return runtime_unit::finish();
}
