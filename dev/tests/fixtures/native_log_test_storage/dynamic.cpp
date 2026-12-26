#include <cx/test/native_test_storage.hpp>
int read(int index){
  cx::test::NativeTestResultStorage counters{1u,2u,3u,0u};
  return counters[index]==0u?0:1;
}
