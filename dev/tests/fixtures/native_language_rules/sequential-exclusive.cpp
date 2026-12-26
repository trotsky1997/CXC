int main() {
    int owner=1;
    { int& a=owner; a=7; }
    { int& b=owner; b=42; }
    return owner;
}
