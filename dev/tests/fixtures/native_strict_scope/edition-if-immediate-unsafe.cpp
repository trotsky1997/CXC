constexpr int choose() {
    if consteval { return 1 / 0; }
    else { return 42; }
}
int main() {
    constexpr int value = choose();
    return value;
}
