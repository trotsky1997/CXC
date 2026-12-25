constexpr int choose() {
    if consteval { return 17; }
}
int main() { return choose(); }
