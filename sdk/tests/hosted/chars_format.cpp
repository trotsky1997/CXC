#include <format>
#include <iostream>
int main() {
    return std::format("{} {} {} {} {:g} {:.1f}", 1e5, 1e-4, 1e7f, 1e7, 1e7, 1e5)
        !="100000 0.0001 1e+07 10000000 1e+07 100000.0";
}
