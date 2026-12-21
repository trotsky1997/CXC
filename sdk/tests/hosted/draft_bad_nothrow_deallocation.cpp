// P3424R2
struct Storage { static void operator delete(void*) noexcept(false); };
