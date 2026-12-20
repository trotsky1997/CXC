#include <hazard_pointer>
#include <atomic>
#include <array>
#include <memory>
#include <type_traits>
static_assert(__cpp_lib_hazard_pointer>=202611L);
static_assert(!std::is_copy_constructible_v<std::hazard_pointer>);
std::atomic<int> released;
struct Cell:std::hazard_pointer_obj_base<Cell>{int n;explicit Cell(int value):n(value){}~Cell(){released++;}};
int main(){
  auto* a=new Cell(123);std::atomic<Cell*> source{a};auto h=std::make_hazard_pointer();
  if (h.empty()||h.protect(source)!=a)return 1;
  std::array<std::hazard_pointer,3> handles;handles[1]=std::move(h);if(!h.empty())return 2;
  std::make_hazard_pointer_batch(handles); if(handles[0].empty()||handles[1].empty()||handles[2].empty())return 3;
  auto* b=new Cell(432);source.store(b);a->retire();std::hazard_pointer_try_reclamation();if(released||a->n!=123)return 4;
  Cell* tmp=a;if(handles[2].try_protect(tmp,source)||tmp!=b)return 5;
  handles[1].reset_protection();std::hazard_pointer_try_reclamation();if(released!=1)return 6;
  std::swap(handles[0],handles[1]);std::clear_hazard_pointer_batch(handles);if(!handles[0].empty())return 7;
  {std::hazard_pointer_cohort cohort;source.store(nullptr);b->retire_to_cohort(cohort); }
  return released!=2;}
