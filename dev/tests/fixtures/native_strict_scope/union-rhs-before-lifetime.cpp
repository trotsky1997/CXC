union Box { int value; int tag; };
int main(){ Box box{.value=42}; box.tag=box.tag; return box.tag; }
