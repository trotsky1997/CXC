constexpr int choose() {
    if consteval { return 17; }
    else { return 42; }
}
int main() {
    constexpr int value = choose();
    if (value == 17) return choose();
    return 0;
}
