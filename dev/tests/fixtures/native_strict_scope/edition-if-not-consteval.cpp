constexpr int choose() {
    if ! consteval { return 42; }
    else { return 17; }
}
int main() {
    constexpr int value = choose();
    if (value == 17) return choose();
    return 0;
}
