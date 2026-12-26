union Box { int value; bool tag; };
int main(){ Box box{.value=42}; return box.value; }
