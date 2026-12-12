#include <cstdio>
extern "C" int computed_dependent(int);
int main() {
    if (computed_dependent(0) != 5 || computed_dependent(1) != 9) return 1;
    std::puts("dependent computed goto passed");
}
