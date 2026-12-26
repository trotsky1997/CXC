int main() {
    int owner=42;
    const int& first=owner;
    int& second=owner;
    return first==second?42:1;
}
