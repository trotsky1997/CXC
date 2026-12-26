int read(const int* p){return *p;}
int main(){ int x=42; return read(&x); }
