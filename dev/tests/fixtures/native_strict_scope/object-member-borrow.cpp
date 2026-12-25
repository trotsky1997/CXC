struct Box { int value; int tag; };
int main(){
    Box box{42,7};
    const int& ref=box.value;
    return ref;
}
