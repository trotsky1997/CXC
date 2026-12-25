struct Box { int value; bool tag; };
int main(){
    const Box box{42,true};
    if(box.tag) return box.value;
    return 0;
}
