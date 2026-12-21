// P3424R2
struct Storage { static void operator delete(void*) noexcept; };
static_assert(noexcept(Storage::operator delete(nullptr)));
int main(){}
