// P3847R1
int main(){
    int x=1, y=2, z=3;
    auto check = [z,x,y]{return &z < &x && &x < &y;};
    return !check();
}
