// SPDX-License-Identifier: Apache-2.0
#include "driver/native_cpp2_source_map.h"

extern "C" int step_one(int n) { return n + 1; }
extern "C" int step_three(int n) { return n + 3; }
extern "C" int widen(long n) { return static_cast<int>(n) + 1; }
extern "C" int through(int (*callback)(int), int n) { return callback(n); }
extern "C" int count_down(int n) {
    if (!n) return 0;
    return 1 + count_down(n - 1);
}

#ifndef PICK
#define PICK step_one
#endif
extern "C" int twice(int n) { return PICK(PICK(n)); }

int main() {
    driver::NativeCpp2SourceMap map;
    map.reset("ab");
    std::string generated;
    map.append(generated, "ab", 0, 2);
    driver::NativeCpp2MappedPoint point;
    if (!map.point(1, point) || !point.exact || point.column != 2) return 90;
    return twice(30) + count_down(3) + through(step_one, 1) + widen(3);
}
