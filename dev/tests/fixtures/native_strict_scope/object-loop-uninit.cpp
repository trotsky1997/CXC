struct Box { int value; int tag; };
int main(){
    for(int i=0;i<2;++i){
        Box box;
        box.value=42;
    }
    return 0;
}
