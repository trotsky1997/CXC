int main() {
    int owner=42;
    int& first=owner;
    int& second=owner;
    return first==second?42:1;
}
