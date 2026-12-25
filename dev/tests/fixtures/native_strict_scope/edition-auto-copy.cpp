int main() {
    const int owner = 42;
    int x = auto(owner);
    int y = auto{x};
    x = 17;
    return y;
}
