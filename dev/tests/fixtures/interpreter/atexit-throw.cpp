extern "C" int atexit(void (*)());
struct Error {};
void failed_exit() { throw Error(); }
int main() { if (atexit(failed_exit)) return 1; return 42; }
