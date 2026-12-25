int main(){
    int value=0;
    for(int i=0;i<3;++i){
        int local=42;
        value=local;
    }
    return value;
}
