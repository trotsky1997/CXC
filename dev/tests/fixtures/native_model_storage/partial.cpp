#include <cx/model/model_storage.hpp>
int main(){
  cx::ModelIndexStorage slots{1,2};
  return slots[63];
}
