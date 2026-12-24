extern int atexit(void (*callback)(void));
extern int puts(const char*);
void first(void) { puts("A"); }
void added(void) { puts("C"); }
void second(void) { puts("B"); atexit(added); }
int main(void) {
    if (atexit(first) || atexit(second)) return 1;
    puts("main");
    return 42;
}
