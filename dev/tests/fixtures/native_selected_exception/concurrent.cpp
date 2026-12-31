// SPDX-License-Identifier: Apache-2.0
#include <exception>
#include <thread>
#include <atomic>
struct Ticket {
    std::atomic<int>* live;
    int number;
    Ticket(std::atomic<int>* l,int n):live(l),number(n){++*live;}
    Ticket(const Ticket& t):live(t.live),number(t.number){++*live;}
    ~Ticket(){--*live;}
};
int main(){
    std::atomic<int> live{0},count{0};
    std::exception_ptr saved;
    std::thread origin([&](){
        try{throw Ticket(&live,42);}catch(...){saved=std::current_exception();}
    });
    origin.join();
    if(!saved||live.load()!=1||std::current_exception())return 1;
    auto run=[&](){
        for(int i=0;i<32;++i){
            auto local=saved;
            try{std::rethrow_exception(local);}
            catch(const Ticket& t){
                if(t.number==42&&std::current_exception()==local)++count;
            }
            if(std::current_exception())return;
        }
    };
    std::thread a(run),b(run);
    run();
    a.join();b.join();
    if(count.load()!=96||live.load()!=1)return 2;
    saved=nullptr;
    return live.load()==0?42:3;
}
