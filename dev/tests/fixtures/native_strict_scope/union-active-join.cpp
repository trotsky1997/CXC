union Box { int value; int tag; };
int choose(bool b){ Box box{.tag=7}; if(b) box.value=42; else box.value=17; return box.value; }
int main(){if(choose(false)!=17)return 1;return choose(true);}
