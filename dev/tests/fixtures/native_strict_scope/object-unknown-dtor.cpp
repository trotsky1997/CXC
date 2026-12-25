struct Box { int value; ~Box(){} };
int main(){ Box box{42}; return box.value; }
