static int recur(const int& value) {
    return recur(value);
}
int main() {
    const int owner=42;
    return recur(owner);
}
