// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <cx/native_output.hpp>

// Actual driver program_path/facts_path shapes: counted readlink bytes,
// independent owning copy and a literal suffix. No open or ambient path read.
int main() {
    const char path[]="/tmp/cxc-json-XXXXXX";
    std::string directory(path,sizeof(path)-1);
    std::string fallback(directory);
    std::string facts=directory+"/facts.jsonl";
    if(directory.size()!=sizeof(path)-1 || fallback!=directory)return 1;
    if(facts.compare("/tmp/cxc-json-XXXXXX/facts.jsonl")!=0)return 2;
    if(facts.c_str()[facts.size()]!='\0')return 3;
    fallback.clear();
    if(!fallback.empty()||directory.size()!=sizeof(path)-1)return 4;
    auto& out=cx::native::standard_output();
    out.write(facts.data(),facts.size()).character('\n');
    return out.flush()&&out.good()?42:5;
}
