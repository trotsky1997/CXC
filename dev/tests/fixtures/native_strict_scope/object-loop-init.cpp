struct Box { int value; int tag; };
int main(){
    int result=0;
    for(int i=0;i<2;++i){
        Box box{42,7};
        result=box.value;
    }
    return result;
}
