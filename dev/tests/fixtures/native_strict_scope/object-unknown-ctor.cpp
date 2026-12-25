struct Box { int value; Box(int x):value(x){} };
int main(){ Box box(42); return box.value; }
