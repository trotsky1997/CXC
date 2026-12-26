static int read(const int& value) {
    const int* address=&value;
    return value;
}
int main() {
    const int owner=42;
    return read(owner);
}
