int initialized = 41;
char message[] = "global text";

int add_one(int value) {
    return value + 1;
}

int main() {
    int *number = &initialized;
    char *text = message;
    *number = add_one(*number);
    puts(text);
    return *number == 42 ? 0 : 1;
}
