int select(int value) { return value; }
int select(unsigned int value) = delete("choose signed " "input");
int main() { return select(42); }
