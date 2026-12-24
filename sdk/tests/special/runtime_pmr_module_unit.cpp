// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    alignas(128) std::byte storage[512];
    std::pmr::monotonic_buffer_resource arena(storage,sizeof(storage));
    {
        std::pmr::polymorphic_allocator<int> allocator(&arena);
        std::vector<int,std::pmr::polymorphic_allocator<int>> values{allocator};
        values.push_back(21);values.push_back(42);
        auto* object=allocator.new_object<int>(7);
        const bool good=values[0]==21 && values[1]==42 && *object==7;
        allocator.delete_object(object);
        if(!good)return 1;
    }
    arena.release();
    return arena.upstream_resource()==std::pmr::get_default_resource()?0:2;
}
