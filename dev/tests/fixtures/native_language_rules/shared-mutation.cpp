int main() {
    int owner=41;
    const int& loan=owner;
    owner=42;
    return loan;
}
