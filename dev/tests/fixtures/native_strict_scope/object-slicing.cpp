struct Base { int value; };
struct Child : Base { int tag; };
int main(){ Child child{{42},7}; Base base=child; return base.value; }
