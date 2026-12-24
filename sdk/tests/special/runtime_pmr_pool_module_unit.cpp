// SPDX-License-Identifier: Apache-2.0
import std;
int main(){
    std::pmr::pool_options options{4,128};
    std::pmr::unsynchronized_pool_resource local(options);
    std::pmr::synchronized_pool_resource shared(options);
    {
        std::vector<int,std::pmr::polymorphic_allocator<int>> values{std::pmr::polymorphic_allocator<int>(&local)};
        values.push_back(21);values.push_back(42);
        if(values[0]!=21 || values[1]!=42)return 1;
    }
    std::pmr::polymorphic_allocator<int> allocator(&shared);
    int* value=allocator.new_object<int>(7);
    std::thread worker([allocator,value]()mutable{allocator.delete_object(value);});
    worker.join();local.release();shared.release();
    return local.options().max_blocks_per_chunk==4 && shared.options().largest_required_pool_block>=128?0:2;
}
