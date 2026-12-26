int checked(int value) {
    if(value>=0) {
        if(value<=41)return value+1;
    }
    return 0;
}
int main(){return checked(41);}
