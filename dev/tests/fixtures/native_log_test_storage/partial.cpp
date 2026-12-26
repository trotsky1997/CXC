#include <cx/test/native_test_storage.hpp>
int main(){
  cx::test::NativeTestResultStorage counters{1u,2u};
  return counters[0]==1u?0:1;
}
