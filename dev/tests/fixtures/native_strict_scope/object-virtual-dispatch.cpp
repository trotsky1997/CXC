struct Box { virtual int value(){return 42;} };
int main(){ Box box; return box.value(); }
