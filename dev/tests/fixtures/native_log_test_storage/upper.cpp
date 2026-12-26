#include <cx/test/native_test_storage.hpp>
int main(){
  cx::test::NativeTestResultStorage counters{1u,2u,3u,0u};
  return counters[4]==0u?0:1;
}
