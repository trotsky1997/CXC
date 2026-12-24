#include "../src/interpreter/repl_array_storage.hpp"
#include "../src/interpreter/repl.hpp"

#include <cstdint>
#include <iostream>

using namespace cxc::interpret;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::cerr << "Check failed at line " << __LINE__ << ": " #condition "\n"; \
        return 1; \
    } \
} while (false)

int main() {
    auto zero = make_integer(K::I32, 0);
    auto one = make_integer(K::I32, 1);
    auto two = make_integer(K::I32, 2);
    auto negative = make_integer(K::I32, static_cast<std::uint64_t>(-1));
    auto wide = make_integer(K::I64, 42);
    CHECK(zero && one && two && negative && wide);

    auto array = make_repl_array(K::I32, 3, false, true, {*wide});
    CHECK(array);
    auto first = read_repl_array(*array, *zero);
    auto last = read_repl_array(*array, *two);
    CHECK(first && first->kind == K::I32 && signed_value(*first) == 42);
    CHECK(last && signed_value(*last) == 0);
    auto written = write_repl_array(*array, *one, *wide);
    CHECK(written && written->kind == K::I32);
    auto read = read_repl_array(*array, *one);
    CHECK(read && signed_value(*read) == 42);

    auto uninitialized = make_repl_array(K::I32, 2, false, false, {});
    CHECK(uninitialized);
    CHECK(read_repl_array(*uninitialized, *zero).error.code == ErrorCode::uninitialized);
    CHECK(write_repl_array(*uninitialized, *zero, *one));
    CHECK(read_repl_array(*uninitialized, *zero));
    CHECK(read_repl_array(*array, *negative).error.code == ErrorCode::bounds);
    CHECK(read_repl_array(*array, *two));
    auto three = make_integer(K::I32, 3);
    CHECK(three);
    CHECK(write_repl_array(*array, *three, *one).error.code == ErrorCode::bounds);

    auto constant = make_repl_array(K::I32, 1, true, true, {});
    CHECK(constant);
    CHECK(write_repl_array(*constant, *zero, *one).error.code == ErrorCode::type);
    auto unchanged = read_repl_array(*constant, *zero);
    CHECK(unchanged && signed_value(*unchanged) == 0);
    CHECK(!make_repl_array(K::I32, 1, false, true, {*one, *two}));
    CHECK(make_repl_array(K::I32, 4097, false, false, {}).error.code == ErrorCode::limit);
    CHECK(!make_repl_array(K::Void, 1, false, false, {}));
    auto floating_index = make_float(K::F64, 0.0);
    CHECK(floating_index);
    CHECK(read_repl_array(*array, *floating_index).error.code == ErrorCode::type);
    return 0;
}
