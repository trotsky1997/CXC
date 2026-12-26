#include <cx/test/native_test_storage.hpp>
int main(){
  cx::test::NativeTestResultStorage counters{1u,2u,3u,0u};
  counters[-1]=1u;return 0;
}
