#pragma once
// Actual Linux x64 Variant-II native linker and selected worker ABI.
namespace cx::native::thread_abi {
struct alignas(16) Control {
    Control* self;
    void* storage;
    __SIZE_TYPE__ floor, ceiling;
};
static_assert(sizeof(Control)==32 && alignof(Control)==16);
inline constexpr unsigned self_offset=__builtin_offsetof(Control,self);
inline constexpr unsigned storage_offset=__builtin_offsetof(Control,storage);
inline constexpr unsigned floor_offset=__builtin_offsetof(Control,floor);
inline constexpr unsigned ceiling_offset=__builtin_offsetof(Control,ceiling);
static_assert(self_offset==0 && storage_offset==8 && floor_offset==16 && ceiling_offset==24);
}
