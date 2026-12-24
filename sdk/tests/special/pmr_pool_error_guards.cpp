// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <exception>
#include <limits>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected(){cx::rt::println("rejected");cxcrt_exit(0);}
int main(int argc,char** argv){
    if(argc!=2)return 1;
    std::set_terminate(rejected);
    switch(argv[1][0]){
    case 'u':{std::pmr::unsynchronized_pool_resource pool(static_cast<std::pmr::memory_resource*>(nullptr));break;}
    case 's':{std::pmr::synchronized_pool_resource pool(static_cast<std::pmr::memory_resource*>(nullptr));break;}
    case 'n':{
        std::pmr::unsynchronized_pool_resource pool(std::pmr::null_memory_resource());
        static_cast<void>(pool.allocate(8));break;
    }
    case 'o':{
        std::pmr::synchronized_pool_resource pool;
        static_cast<void>(pool.allocate(std::numeric_limits<std::size_t>::max(),64));break;
    }
    }
    return 2;
}
