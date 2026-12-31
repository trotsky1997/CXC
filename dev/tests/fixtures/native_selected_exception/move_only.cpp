// SPDX-License-Identifier: Apache-2.0
#include <initializer_list>
#include <exception>
#include <utility>

struct MoveOnly {
    int value;
    explicit MoveOnly(int v) : value(v) {}
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&& other) noexcept : value(other.value) { other.value = 0; }
};

int main() {
    MoveOnly source(7);
    std::exception_ptr empty;
    if (empty) return 1;

    std::exception_ptr first;
    try {
        throw std::move(source);
    } catch (const MoveOnly& caught) {
        if (caught.value != 7) return 2;
        first = std::current_exception();
    }
    if (!first) return 3;
    if (source.value != 0) return 4;

    std::exception_ptr second = first;
    if (second != first) return 5;

    std::exception_ptr third = std::move(second);
    if (second) return 6;
    if (third != first) return 7;

    second = third;
    if (second != first) return 8;
    third = std::exception_ptr{};
    if (third) return 9;

    int rethrows = 0;
    for (std::exception_ptr held : {first, second}) {
        try {
            std::rethrow_exception(held);
        } catch (const MoveOnly& caught) {
            if (caught.value != 7) return 10;
            ++rethrows;
        } catch (...) {
            return 11;
        }
    }
    if (rethrows != 2) return 12;

    first = std::exception_ptr{};
    try {
        std::rethrow_exception(second);
    } catch (const MoveOnly& caught) {
        if (caught.value != 7) return 13;
    } catch (...) {
        return 14;
    }

    second = std::exception_ptr{};
    return 42;
}
