union Box { int value; int tag; };
int main(){ Box box{.value=42}; return box.tag; }
