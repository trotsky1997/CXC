struct Box { int value; int tag; };
const int& escape(){
    Box box{42,7};
    return box.value;
}
int main(){return 0;}
