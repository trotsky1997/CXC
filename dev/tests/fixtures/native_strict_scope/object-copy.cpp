struct Box { int value; int tag; };
int main(){
    Box box{42,7};
    Box copy=box;
    return copy.value;
}
