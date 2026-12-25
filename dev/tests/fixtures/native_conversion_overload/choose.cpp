int choose(int x) { return x; }
int choose(unsigned int x) { return 22; }
int choose(long x) { return 33; }
int exact() { return choose(42); }
int promoted() { return choose(true); }
int unsigned_exact() { return choose(42u); }
int exact_again() { return choose(42); }
