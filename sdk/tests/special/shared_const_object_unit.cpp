// SPDX-License-Identifier: Apache-2.0
#ifdef CX_TEST_NATIVE_SHARED_CONST
#include <cx/memory.hpp>
#else
#include <memory>
#endif
#include <cstdlib>

namespace {

void require(bool condition)
{
    if (!condition)
        std::abort();
}

struct Tracked
{
    int value;
    int* destructions;

    Tracked(int value, int& destructions)
        : value(value), destructions(&destructions) {}

    ~Tracked() { ++*destructions; }

    Tracked(const Tracked&) = delete;
    Tracked& operator=(const Tracked&) = delete;
};

}

int main()
{
    {
        auto scalar = std::make_shared<const int>(42);
        require(scalar && *scalar == 42);
        require(scalar.use_count() == 1);
    }

    int destructions = 0;
    std::weak_ptr<const Tracked> observer;
    {
        auto object = std::make_shared<const Tracked>(42, destructions);
        require(object && object->value == 42);
        observer = object;
        {
            auto locked = observer.lock();
            require(locked && locked.get() == object.get());
            require(object.use_count() == 2);
            object.reset();
            require(!observer.expired());
            require(destructions == 0);
            require(locked->value == 42);
        }
        require(observer.expired());
        require(!observer.lock());
        require(destructions == 1);
    }
    observer.reset();
    require(destructions == 1);

    {
        auto ordinary = std::make_shared<Tracked>(17, destructions);
        std::shared_ptr<const Tracked> converted = ordinary;
        require(converted.get() == ordinary.get());
        require(converted.use_count() == 2);
        ordinary.reset();
        require(converted && converted->value == 17);
        require(destructions == 1);
    }
    require(destructions == 2);

    {
        auto allocated = std::allocate_shared<const Tracked>(
            std::allocator<Tracked>{}, 23, destructions);
        require(allocated && allocated->value == 23);
        observer = allocated;
        allocated.reset();
        require(observer.expired());
        require(destructions == 3);
        observer.reset();
    }
    require(destructions == 3);

#if defined(CX_TEST_NATIVE_SHARED_CONST) || (defined(__cpp_lib_shared_ptr_arrays) && __cpp_lib_shared_ptr_arrays >= 201707L)
    {
        auto array = std::make_shared<const int[]>(4);
        require(bool(array));
        for (unsigned i = 0; i < 4; ++i)
            require(array[i] == 0);
        std::weak_ptr<const int[]> weak = array;
        auto locked = weak.lock();
        require(locked && locked.get() == array.get());
        array.reset();
        require(!weak.expired());
        locked.reset();
        require(weak.expired());
    }
#endif

    return 0;
}
