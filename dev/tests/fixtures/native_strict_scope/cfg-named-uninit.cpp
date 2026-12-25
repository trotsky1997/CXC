int main(){
    int value;
    outer: for(int i=0;i<2;++i){
        for(int j=0;j<2;++j){
            continue outer;
        }
        value=42;
    }
    return value;
}
