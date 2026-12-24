int initialize();
int& recursive() { static int value = initialize(); return value; }
int initialize() { return recursive(); }
int main() { return recursive(); }
