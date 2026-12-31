// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_allocation_api.hpp>
#include <cstddef>
#include <cx/char_traits_core.hpp>
#include <cx/base64_bytes_core.hpp>
#include <cx/utility_core.hpp>

namespace cx::rt {

// Dynamic char backing storage for a future Native char-string owner.
// Actual selected C allocation provider, explicit per-owner byte limit,
// and permanent NUL terminator. Payload may contain embedded NULs.
// This is not std::basic_string, an allocator-aware vector or a view.
class owned_char_storage {
    char* bytes_;
    std::size_t size_;
    std::size_t capacity_;
    std::size_t limit_;
    bool valid_;
    char empty_;

    std::size_t growth(std::size_t required) const noexcept {
        std::size_t next = capacity_ ? capacity_ : (limit_ < 16 ? limit_ : 16);
        while (next < required) {
            if (next > limit_ / 2) { next = limit_; break; }
            next *= 2;
        }
        return next;
    }

    static char* allocate(std::size_t capacity) noexcept {
        return static_cast<char*>(std::malloc(capacity+1));
    }

    void publish(char* fresh,std::size_t used,std::size_t cap) noexcept {
        char* previous = bytes_;
        bytes_ = fresh; size_ = used; capacity_ = cap;
        if (previous) std::free(previous);
    }

    void release() noexcept {
        if (bytes_) std::free(bytes_);
        bytes_ = nullptr; size_ = capacity_ = 0; empty_ = '\0';
    }

public:
    explicit owned_char_storage(std::size_t limit) noexcept
        : bytes_(nullptr), size_(0), capacity_(0),
          limit_(limit == static_cast<std::size_t>(-1) ? 0 : limit),
          valid_(limit != static_cast<std::size_t>(-1)), empty_('\0') {}
    owned_char_storage(const owned_char_storage&) = delete;
    owned_char_storage& operator=(const owned_char_storage&) = delete;
    ~owned_char_storage() noexcept { release(); }

    owned_char_storage(owned_char_storage&& other) noexcept
        : bytes_(other.bytes_), size_(other.size_), capacity_(other.capacity_),
          limit_(other.limit_), valid_(other.valid_), empty_('\0') {
        other.bytes_ = nullptr; other.size_ = other.capacity_ = 0; other.empty_ = '\0';
    }
    owned_char_storage& operator=(owned_char_storage&& other) noexcept {
        if (this != &other) {
            release();
            bytes_ = other.bytes_; size_ = other.size_; capacity_ = other.capacity_;
            limit_ = other.limit_; valid_ = other.valid_;
            other.bytes_ = nullptr; other.size_ = other.capacity_ = 0; other.empty_ = '\0';
        }
        return *this;
    }

    bool valid() const noexcept { return valid_; }
    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }
    std::size_t limit() const noexcept { return limit_; }
    bool empty() const noexcept { return size_ == 0; }
    // Borrowed writable payload of size() bytes; do not alter its
    // terminator, and reacquire after a storage-changing operation.
    char* data() noexcept { return bytes_ ? bytes_ : &empty_; }
    const char* data() const noexcept { return bytes_ ? bytes_ : &empty_; }
    const char* c_str() const noexcept { return data(); }

    bool try_reserve(std::size_t requested) noexcept {
        if (!valid_ || requested > limit_) return false;
        if (requested <= capacity_) return true;
        char* fresh = allocate(requested);
        if (!fresh) return false;
        char_traits_core::copy(fresh,data(),size_+1);
        publish(fresh,size_,requested);
        return true;
    }

    bool try_assign(const char* source,std::size_t count) noexcept {
        if (!valid_ || count > limit_ || (count && !source)) return false;
        if (count <= capacity_) {
            if (count) char_traits_core::move(data(),source,count);
            size_ = count; data()[size_] = '\0';
            return true;
        }
        const std::size_t cap = growth(count);
        char* fresh = allocate(cap);
        if (!fresh) return false;
        // Old storage stays alive until the source is fully read.
        char_traits_core::copy(fresh,source,count);
        fresh[count] = '\0';
        publish(fresh,count,cap);
        return true;
    }

    bool try_append(const char* source,std::size_t count) noexcept {
        if (!valid_ || count > limit_-size_ || (count && !source)) return false;
        if (!count) return true;
        const std::size_t next = size_ + count;
        if (next <= capacity_) {
            char_traits_core::move(data()+size_,source,count);
            size_ = next; data()[size_] = '\0';
            return true;
        }
        const std::size_t cap = growth(next);
        char* fresh = allocate(cap);
        if (!fresh) return false;
        // Source may alias the old payload. Do not reallocate/free it
        // or compare unrelated pointers before copying both ranges.
        char_traits_core::copy(fresh,data(),size_);
        char_traits_core::copy(fresh+size_,source,count);
        fresh[next] = '\0';
        publish(fresh,next,cap);
        return true;
    }

    // Exactly a whole live backing owner as replacement. Clamp removal,
    // validate limit before addition, and retain old storage on refusal.
    bool try_replace_from(std::size_t position,std::size_t count,
                          const owned_char_storage& replacement) noexcept {
        if (!valid_ || !replacement.valid_ || position>size_) return false;
        const std::size_t available=size_-position;
        const std::size_t removed=count<available?count:available;
        const std::size_t retained=size_-removed;
        const std::size_t inserted=replacement.size_;
        if (inserted>limit_-retained) return false;
        if (!removed && !inserted) return true;
        if(this==&replacement && removed==size_) return true;
        const std::size_t next=retained+inserted;
        const std::size_t tail=available-removed;
        if(next<=capacity_) {
            // If replacement is self, tail starts at position+size_
            // (at or beyond the original end). The old payload is
            // intact until the overlap-safe whole-source transfer.
            if(tail) char_traits_core::move(data()+position+inserted,
                                            data()+position+removed,tail);
            if(inserted) char_traits_core::move(data()+position,replacement.data(),inserted);
            size_=next;data()[size_]='\0';return true;
        }
        const std::size_t cap=growth(next);
        char* fresh=allocate(cap);
        if(!fresh)return false;
        // Read all ranges of the old owner before the single publish.
        char_traits_core::copy(fresh,data(),position);
        char_traits_core::copy(fresh+position,replacement.data(),inserted);
        char_traits_core::copy(fresh+position+inserted,
                              data()+position+removed,tail);
        fresh[next]='\0';publish(fresh,next,cap);return true;
    }

    bool try_resize(std::size_t requested,char fill = '\0') noexcept {
        if (!valid_ || requested > limit_) return false;
        if (requested > capacity_ && !try_reserve(growth(requested))) return false;
        if (requested > size_) char_traits_core::assign(data()+size_,requested-size_,fill);
        size_ = requested; data()[size_] = '\0';
        return true;
    }

    bool try_push_back(char value) noexcept { return try_append(&value,1); }
    void clear() noexcept { size_ = 0; data()[0] = '\0'; }
    bool try_assign_from(const owned_char_storage& other) noexcept {
        return other.valid_ && try_assign(other.data(),other.size_);
    }
};

namespace char_storage_detail {
struct base64_sink {
    owned_char_storage& output;
    bool operator()(const char* bytes,std::size_t count) noexcept {
        return output.try_append(bytes,count);
    }
};
}

// Transactional replacement from the exact shared production encoder.
// The old output stays intact (even when input aliases it) until every
// emitted byte has actually been stored in the single reserved candidate.
inline bool try_encode_base64(owned_char_storage& output,const char* input,std::size_t count) noexcept {
    std::size_t encoded = 0;
    if (!output.valid() || (count && !input) ||
        !base64_encoded_size(count,encoded) || encoded > output.limit()) return false;
    owned_char_storage candidate(output.limit());
    if (!candidate.try_reserve(encoded)) return false;
    char_storage_detail::base64_sink sink{candidate};
    if (!emit_base64_bytes(input,count,sink)) return false;
    output = cx::rt::move(candidate);
    return true;
}

} // namespace cx::rt
