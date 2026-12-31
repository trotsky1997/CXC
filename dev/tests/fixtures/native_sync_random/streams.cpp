// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <sstream>
#include <string>
#include <syncstream>
#include <thread>
#include <utility>

void write_group(std::ostream&,char);
struct Short : std::streambuf {
    std::string data;
    int flushes=0;
    std::streamsize xsputn(const char* bytes,std::streamsize n) override {
        if(data.empty() && n>2)n=2;
        data.append(bytes,static_cast<std::size_t>(n));
        return n;
    }
    int sync() override { ++flushes;return 0; }
};

int main() {
    std::ostringstream out;
    {
        std::osyncstream a(out);
        a << "abc" << 42 << std::flush;
        if(!out.str().empty())return 1;
        a.emit();
        if(out.str()!="abc42")return 2;
        a<<std::emit_on_flush<<"!"<<std::flush;
        if(out.str()!="abc42!")return 3;
        a<<std::noemit_on_flush<<"x"<<std::flush;
        if(out.str()!="abc42!")return 4;
        std::osyncstream moved(std::move(a));
        moved<<std::flush_emit;
        if(out.str()!="abc42!x")return 5;
    }
    const std::string body("z\0q",3);
    std::osyncstream(out)<<body;
    if(out.str()!=std::string("abc42!xz\0q",10))return 6;
    Short small;
    {
        std::osyncstream stream(&small);
        stream<<"123456"<<std::flush;
        stream.emit();
        if(!stream.fail() || stream.bad() || small.data!="12" || small.flushes)return 7;
    }
    if(small.data!="123456" || small.flushes!=1)return 8;
    std::ostringstream sink;
    std::atomic<bool> ready(false);
    auto writer=[&](int id){
        while(!ready.load(std::memory_order_acquire))std::this_thread::yield();
        char tag=static_cast<char>('A'+id);
        for(int i=0;i<128;++i) {
            if(id&1) write_group(sink,tag);
            else {
                std::osyncstream group(sink);
                group<<'[';
                for(int j=0;j<30;++j)group.put(tag);
                group<<"]\n";
            }
        }
    };
    std::thread a(writer,0), b(writer,1), c(writer,2), d(writer,3);
    ready.store(true,std::memory_order_release);
    a.join();b.join();c.join();d.join();
    auto text=sink.str();
    if(text.size()!=4*128*33)return 9;
    int counts[4]={};
    for(size_t i=0;i<text.size();i+=33){
        if(text[i]!='[' || text[i+31]!=']' || text[i+32]!='\n')return 10;
        const char tag=text[i+1];
        if(tag<'A'||tag>'D')return 11;
        for(int j=1;j<=30;++j)if(text[i+j]!=tag)return 12;
        ++counts[tag-'A'];
    }
    for(int count:counts)if(count!=128)return 13;
    return 42;
}
