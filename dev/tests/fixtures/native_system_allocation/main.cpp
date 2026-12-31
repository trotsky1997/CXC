// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
#include <new>
#include <unistd.h>
#ifdef __CX_NATIVE_SYSTEM_ABI__
#include <pthread.h>
#include <sys/wait.h>
#endif

extern "C" int atexit(void (*)()) noexcept;
namespace {
void emit(char c) { ::write(1, &c, 1); }
void again() { emit('R'); }
void callback() { emit('A'); atexit(again); }
struct Trace {
    char c;
    ~Trace() { emit(c); }
};
Trace global{'G'};
void touch(char x) {
    static Trace object{x};
    static thread_local Trace tls{'T'};
    if (tls.c != 'T' || object.c != 'S') emit('!');
}

using Wide = unsigned __int128;
volatile Wide numerator = (Wide(1) << 100) + 15;
volatile Wide divisor = Wide(1) << 70;
volatile __SIZE_TYPE__ huge = ~static_cast<__SIZE_TYPE__>(0);

int destroyed = 0;
struct Owned {
    int value;
    ~Owned() { ++destroyed; }
};
struct Transfer {
    unsigned char* bytes;
    Owned* object;
    int* items;
};
void* exchange(void* arg) {
    auto* slot = static_cast<Transfer*>(arg);
    if (slot->bytes[6] != 13 || slot->object->value != 17 || slot->items[4] != 3)
        return nullptr;
    std::free(slot->bytes);
    delete slot->object;
    delete[] slot->items;
    slot->bytes = static_cast<unsigned char*>(std::calloc(20, 8));
    if (!slot->bytes) return nullptr;
    slot->object = new Owned{19};
    slot->items = new int[8];
    slot->items[7] = 42;
    return arg;
}

int lifecycle() {
    auto* p = static_cast<unsigned char*>(std::malloc(8));
    if (!p) return 1;
    p[6] = 13;
    p = static_cast<unsigned char*>(std::realloc(p, 137));
    if (!p || p[6] != 13) return 2;
    Transfer slot{p, new Owned{17}, new int[5]};
    slot.items[4] = 3;
#ifdef __CX_NATIVE_SYSTEM_ABI__
    pthread_t worker{};
    void* result = nullptr;
    if (pthread_create(&worker, nullptr, exchange, &slot) ||
        pthread_join(worker, &result) || result != &slot) return 3;
#else
    if (exchange(&slot) != &slot) return 3;
#endif
    if (destroyed != 1 || slot.object->value != 19 || slot.items[7] != 42)
        return 4;
    for (int i = 0; i < 160; ++i) if (slot.bytes[i]) return 5;
    delete slot.object;
    delete[] slot.items;
    std::free(slot.bytes);
    if (destroyed != 2 || std::calloc(huge, 8)) return 6;
    auto* aligned = static_cast<unsigned char*>(std::aligned_alloc(4096, 8192));
    if (!aligned || (reinterpret_cast<__UINTPTR_TYPE__>(aligned) & 4095)) return 7;
    aligned[8191] = 10;
    std::free(aligned);
    try {
        throw Owned{41};
    } catch (const Owned& x) {
        if (x.value == 41) return 0;
    }
    return 8;
}
}

int main() {
    if (numerator / divisor != (Wide(1) << 30)) return 9;
    if (int code = lifecycle()) return code;
#ifdef __CX_NATIVE_SYSTEM_ABI__
    const pid_t child = ::fork();
    if (child < 0) return 10;
    if (!child) {
        auto* data = new int[4];
        data[3] = 42;
        int code = data[3];
        delete[] data;
        ::_exit(code);
    }
    int status = 0;
    if (::waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 42) return 11;
#endif
    if (atexit(callback)) return 12;
    touch('S');
    touch('Q');
    emit('M');
    return 42;
}
