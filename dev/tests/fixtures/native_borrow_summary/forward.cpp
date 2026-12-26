static int read(const int& value) { return value; }
static int relay(const int& value) { return read(value); }
int main() {
    const int owner=42;
    return relay(owner);
}
