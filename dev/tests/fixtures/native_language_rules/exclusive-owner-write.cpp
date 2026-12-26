int main() {
    int owner=41;
    int& loan=owner;
    owner=42;
    return loan;
}
