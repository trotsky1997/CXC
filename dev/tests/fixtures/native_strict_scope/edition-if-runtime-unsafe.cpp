constexpr int choose(int x) {
    if consteval { return 17; }
    else { return x + 1; }
}
int main() { return choose(41); }
