int main(){
    int value=0;
    for(int i=0;i<3;++i){
        if(i==1) continue;
        value=42;
    }
    return value;
}
