#include <hive>
std::hive<int> make_hive(){ std::hive<int> x;for(int i=0;i<100;++i)x.insert(i);return x; }
