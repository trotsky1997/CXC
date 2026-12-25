int main(){
    int value=0; int wrong=0;
    outer: for(int i=0;i<3;++i){
        for(int j=0;j<2;++j){
            if(i==0) continue outer;
            if(i==2) break outer;
            value=42;
        }
        if(i==0) wrong=7;
        if(i==2) wrong=7;
    }
    if(wrong!=0) return wrong;
    return value;
}
