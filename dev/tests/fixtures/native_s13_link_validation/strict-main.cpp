int choose(bool condition) {
    if (condition) return 42;
    return 1;
}
int main() {
    bool condition = true;
    return choose(condition);
}
