__attribute__((noinline)) int choose(int a,bool b,unsigned c,int d,int e,int f,bool g,int h){
    if(b && g && c==7u && a==1 && d==4 && e==5 && f==6) return h;
    return 0;
}
int main(){ return choose(1,true,7u,4,5,6,true,42); }
