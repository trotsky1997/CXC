// SPDX-License-Identifier: Apache-2.0
#include "frame.hpp"
#include "memory_ops.hpp"
#include <cstdio>

namespace cxc { namespace interpret {
// Call with a fresh Memory instance from the interpreter unit test runner.
// The returned count is the number of failed checks.
int stack_integration_unit(Memory& memory) {
    int failures = 0;
    auto check = [&](bool condition, const char* message) {
        if (!condition) {
            std::fprintf(stderr, "stack integration: %s\n", message);
            ++failures;
        }
    };
    {
        StackStorage stack(memory);
        auto before = stack.allocate(8, 8);
        check(bool(before), "allocate before checkpoint");
        if (!before) return failures;
        auto outer = stack.checkpoint();
        check(bool(outer), "outer checkpoint");
        if (!outer) return failures;
        auto first = stack.allocate(16, 16);
        check(bool(first), "allocate after outer checkpoint");
        if (!first) return failures;
        auto inner = stack.checkpoint();
        check(bool(inner), "inner checkpoint");
        if (!inner) return failures;
        auto second = stack.allocate(32, 32);
        check(bool(second), "allocate after inner checkpoint");
        if (!second) return failures;
        check(bool(memory.zero(*before, 8)), "initial allocation writable");
        check(bool(memory.zero(*first, 16)), "outer allocation writable");
        check(bool(memory.zero(*second, 32)), "inner allocation writable");
        auto restored = stack.restore(*inner);
        check(bool(restored), "restore inner checkpoint");
        check(stack.allocation_count() == 2, "inner restore retains earlier allocations");
        check(!memory.zero(*second, 1), "inner address stale after restore");
        check(bool(memory.zero(*first, 1)), "outer allocation survives inner restore");
        auto replacement = stack.allocate(32, 32);
        check(bool(replacement), "allocate after inner restore");
        check(!memory.zero(*second, 1), "stale address remains invalid after allocation");
        restored = stack.restore(*outer);
        check(bool(restored), "restore outer checkpoint");
        check(stack.allocation_count() == 1, "outer restore retains initial allocation");
        check(!memory.zero(*first, 1), "outer address stale after restore");
        if (replacement) check(!memory.zero(*replacement, 1), "replacement stale after restore");
        check(bool(memory.zero(*before, 8)), "initial allocation survives restore");
    }
    {
        StackStorage first(memory), second(memory);
        auto mark = first.checkpoint();
        check(bool(mark), "checkpoint for ownership test");
        if (mark) check(!second.restore(*mark), "foreign checkpoint rejected");
        check(!first.restore(StackMark{}), "default checkpoint rejected");
        check(!first.allocate(1, 3), "invalid alignment rejected");
    }
    {
        Address stale{};
        {
            StackStorage stack(memory);
            auto address = stack.allocate(4);
            check(bool(address), "allocate for destructor test");
            if (address) stale = *address;
        }
        check(!memory.zero(stale, 1), "destruction releases stack allocations");
    }
    {
        auto source = memory.allocate(4);
        check(bool(source), "allocate copy source");
        if (!source) return failures;
        auto destination = memory.allocate(4);
        check(bool(destination), "allocate copy destination");
        if (destination) {
            check(bool(memory.zero(*source, 4)), "initialize copy source");
            check(bool(memory_copy(memory, *destination, *source, 4)), "copy byte representation");
            auto comparison = memory_compare(memory, *source, *destination, 4);
            check(bool(comparison) && *comparison == 0, "copied bytes match");
            check(!memory_copy(memory, *destination, *source, 5), "copy beyond allocation rejected");
            (void)memory.release(*destination);
        }
        (void)memory.release(*source);
    }
    return failures;
}
} } // namespace cxc::interpret
