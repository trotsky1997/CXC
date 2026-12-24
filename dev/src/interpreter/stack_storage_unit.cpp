#include "stack_storage.hpp"

#include <cassert>

namespace cxc { namespace interpret {

// Small unit entry point intended for the interpreter test harness.
void stack_storage_unit() {
    Memory memory;
    {
        StackStorage stack(memory);
        auto first = stack.allocate(7, 8);
        assert(first && first->offset % 8 == 0);
        auto zero_a = stack.allocate(0);
        auto mark = stack.checkpoint();
        auto later = stack.allocate(16, 16);
        auto zero_b = stack.allocate(0);
        assert(zero_a && zero_b && zero_a->allocation != zero_b->allocation);
        assert(mark && later && later->offset % 16 == 0);
        assert(stack.restore(*mark));
        assert(stack.allocation_count() == 2);
        assert(!stack.restore(*stack.checkpoint()));
    }
    assert(memory.live_bytes() == 0);
}

} } // namespace cxc::interpret
