#include <hive>
std::hive<int> make_hive();
int main(){auto x=make_hive(); int n=0;for(int i:x)n+=i;return n!=4950;}
