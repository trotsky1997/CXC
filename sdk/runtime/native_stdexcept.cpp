// SPDX-License-Identifier: Apache-2.0
#include "include/cx/native_stdexcept_abi.hpp"
#include "include/cx/native_shared_count.hpp"
#include <cx/inline_object_slot.hpp>
#include <cstring>

namespace cx::rt::native_exception_detail {
struct message_block {
    native_shared_detail::strong_count count;
    unsigned char* allocation;
    explicit message_block(unsigned char* raw) noexcept : count(),allocation(raw) {}
};
static_assert(alignof(message_block)<=16);
static_assert(sizeof(std::size_t)==8&&sizeof(void*)==8);

namespace {
unsigned char* payload(message_block* block) noexcept {
    return block->allocation+sizeof(message_block);
}
message_block* create(const char* text,std::size_t bytes) {
    // Use the genuine selected array allocation's checked extent and
    // typed failure; reserve its metadata and the actual NUL before add.
    constexpr std::size_t cap=static_cast<std::size_t>(__PTRDIFF_MAX__)-64;
    if(bytes>cap-sizeof(message_block)-1||!text)throw std::bad_alloc{};
    unsigned char* raw=new unsigned char[sizeof(message_block)+bytes+1];
    // The real allocated byte array supplies aligned storage for the
    // nonthrowing control constructor, plus separate live text bytes.
    auto* block=::new (inline_slot_detail::placement_address{raw}) message_block(raw);
    if(bytes)std::memcpy(payload(block),text,bytes);
    payload(block)[bytes]=0;
    return block;
}
message_block* retain(message_block* block) noexcept {
    // Overflow or an invalid zero count cannot silently become a new
    // owner. This is an invariant failure, never an allocation fallback.
    if(!block->count.try_retain())__builtin_trap();
    return block;
}
void release(message_block* block) noexcept {
    if(block->count.release_one()==1) {
        auto* raw=block->allocation;
        block->~message_block();
        delete[] raw;
    }
}
}
message_owner::message_owner(const char* text)
    : message_owner(text,text?std::strlen(text):0) {}
message_owner::message_owner(const char* text,std::size_t bytes)
    : block_(create(text,bytes)) {}
message_owner::message_owner(const message_owner& other) noexcept
    : block_(retain(other.block_)) {}
message_owner& message_owner::operator=(const message_owner& other) noexcept {
    if(block_!=other.block_) {
        message_block* fresh=retain(other.block_);
        release(block_);
        block_=fresh;
    }
    return *this;
}
message_owner::~message_owner() noexcept { release(block_); }
const char* message_owner::what()const noexcept {
    return reinterpret_cast<const char*>(payload(block_));
}
[[noreturn]] void throw_view_substr_out_of_range() {
    throw std::out_of_range("string_view::substr position out of range");
}
}

namespace std {
#define CX_NATIVE_ERROR_BASE(T) \
T::T(const char* text):message_(text) {} \
T::T(const char* text,std::size_t bytes):message_(text,bytes) {} \
T::T(const T& other)noexcept:message_(other.message_) {} \
T& T::operator=(const T& other)noexcept {message_=other.message_;return *this;} \
T::~T()noexcept=default; \
const char* T::what()const noexcept{return message_.what();}
CX_NATIVE_ERROR_BASE(logic_error)
CX_NATIVE_ERROR_BASE(runtime_error)
#undef CX_NATIVE_ERROR_BASE

#define CX_NATIVE_LOGIC_DERIVED(T) \
T::T(const char* text):logic_error(text) {} \
T::T(const T& other)noexcept:logic_error(other) {} \
T& T::operator=(const T& other)noexcept {logic_error::operator=(other);return *this;} \
T::~T()noexcept=default;
CX_NATIVE_LOGIC_DERIVED(length_error)
CX_NATIVE_LOGIC_DERIVED(invalid_argument)
CX_NATIVE_LOGIC_DERIVED(out_of_range)
#undef CX_NATIVE_LOGIC_DERIVED

overflow_error::overflow_error(const char* text):runtime_error(text) {}
overflow_error::overflow_error(const overflow_error& other)noexcept:runtime_error(other) {}
overflow_error& overflow_error::operator=(const overflow_error& other)noexcept {
    runtime_error::operator=(other);
    return *this;
}
overflow_error::~overflow_error()noexcept=default;
}
