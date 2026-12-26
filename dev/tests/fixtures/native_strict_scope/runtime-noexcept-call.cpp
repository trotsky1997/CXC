int choose(bool condition) noexcept {
    if (condition) return 42;
    return 1;
}
int main() {
    bool condition = noexcept(choose(true));
    return choose(condition);
}
