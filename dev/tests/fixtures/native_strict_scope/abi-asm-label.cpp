int value() asm("alternate");
int value(){return 42;}
int main(){return value();}
