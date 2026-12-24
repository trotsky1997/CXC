struct Failure { int value; explicit Failure(int number) : value(number) {} };
#line 731 "owned-lifetime.cpp"
void raise() { throw Failure(42); }
int main() { raise(); return 0; }
