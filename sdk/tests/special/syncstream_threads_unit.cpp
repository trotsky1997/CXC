// SPDX-License-Identifier: Apache-2.0
#include <syncstream>
#include <sstream>
#include <thread>
#include <array>
#include "runtime_ieee_test.hpp"
int main(){
    std::ostringstream destination;
    std::array<std::thread,4> workers;
    for(int thread=0;thread<4;++thread)workers[thread]=std::thread([&,thread]{
        for(int line=0;line<16;++line){std::osyncstream message(destination);message<<'T'<<thread<<':'<<line<<'\n';}
    });
    for(auto& worker:workers)worker.join();
    bool seen[4][16]{};int count=0;
    std::istringstream lines(destination.str());std::string line;
    while(std::getline(lines,line)){
        std::istringstream parser(line);char marker=0,colon=0;int thread=-1,index=-1;
        parser>>marker>>thread>>colon>>index;
        const bool valid=marker=='T'&&colon==':'&&thread>=0&&thread<4&&index>=0&&index<16&&!parser.fail();
        runtime_unit::expect(valid);
        if(valid){runtime_unit::expect(!seen[thread][index]);seen[thread][index]=true;}
        ++count;
    }
    runtime_unit::expect(count==64);
    for(const auto& thread:seen)for(bool value:thread)runtime_unit::expect(value);
    return runtime_unit::finish();
}
