struct Box { int value; int tag; };
int choose(bool flag){
    Box box;
    if(flag) box.value=42;
    return box.value;
}
int main(){return choose(false);}
