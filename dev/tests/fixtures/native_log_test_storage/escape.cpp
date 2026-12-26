#include <cx/test/native_test_storage.hpp>
const unsigned int& leak(){
  cx::test::NativeTestResultStorage counters{1u,2u,3u,0u};
  return counters[0];
}
