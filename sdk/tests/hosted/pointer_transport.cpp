#include <bit>
#include <cstring>
#include <cstdint>
#include <atomic>
int main() {
    int* ptr = new int(7);
    auto before = std::bit_cast<std::uintptr_t>(ptr);
    delete ptr;
    int *copy;
    std::memcpy(&copy, &ptr, sizeof(copy));
    std::atomic<int*> storage{copy};
    int* volatile token = storage.exchange(nullptr);
    auto after = std::bit_cast<std::uintptr_t>(static_cast<int*>(token));
    return before != after || storage.load() != nullptr;
}
