constexpr int choose() {
    if consteval { return 17; }
    else { int x; return x; }
}
int main() { return choose(); }
