union Box { int value; int tag; };
int choose(bool b){ Box box{.tag=7}; if(b) box.value=42; return box.tag; }
int main(){return choose(true);}
