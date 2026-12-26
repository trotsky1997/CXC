static int read(const int& value) { return value; }
int main() {
    const int owner=42;
    int first=read(owner);
    if (first!=42) return 1;
    return read(owner);
}
