int global = 1;
constexpr int* bad = reinterpret_cast<int*>(reinterpret_cast<__UINTPTR_TYPE__>(&global));
