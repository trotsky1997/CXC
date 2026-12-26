static int change(int& value) { value=42; return value; }
int main() {
    int owner=0;
    return change(owner);
}
