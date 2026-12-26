using Fixed=int[4];
int main(){ Fixed values{17,23,7,0}; values[3]=42; if(values[0]!=17)return 1;return values[3]; }
