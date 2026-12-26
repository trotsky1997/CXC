using Fixed=int[4];
const int& f(){ Fixed values{17,23,7,0}; return values[0]; }
int main(){return f();}
