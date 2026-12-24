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
    case 'n':static_cast<void>(std::pmr::null_memory_resource()->allocate(1));break;
    case 'a':static_cast<void>(std::pmr::new_delete_resource()->allocate(8,3));break;
    case 'o':{
        std::pmr::polymorphic_allocator<> allocator;
        static_cast<void>(allocator.allocate_object<int>(std::numeric_limits<std::size_t>::max()));break;
    }
    case 'u':{std::pmr::monotonic_buffer_resource arena(static_cast<std::pmr::memory_resource*>(nullptr));break;}
    case 'i':{std::pmr::monotonic_buffer_resource arena(std::size_t(0),std::pmr::new_delete_resource());break;}
    case 'b':{std::pmr::monotonic_buffer_resource arena(nullptr,1,std::pmr::new_delete_resource());break;}
    case 'p':{std::pmr::polymorphic_allocator<int> allocator(nullptr);break;}
    case 'e':{
        std::byte storage[16];
        std::pmr::monotonic_buffer_resource arena(storage,sizeof(storage),std::pmr::null_memory_resource());
        static_cast<void>(arena.allocate(17,1));break;
    }
    case 'm':{
        std::pmr::monotonic_buffer_resource arena;
        static_cast<void>(arena.allocate(std::numeric_limits<std::size_t>::max(),64));break;
    }
    }
    return 2;
}
