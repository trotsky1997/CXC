// SPDX-License-Identifier: Apache-2.0
#include <syncstream>
#include <sstream>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
struct limited_buffer:std::streambuf{
    std::string received;
    std::streamsize room=2;
    int flushes=0;
    bool reject_sync=false;
    std::streamsize xsputn(const char* text,std::streamsize count)override{
        auto accepted=std::min(room,count);received.append(text,static_cast<std::size_t>(accepted));room-=accepted;return accepted;
    }
    int sync()override{++flushes;return reject_sync?-1:0;}
};
int main(){
    limited_buffer destination;
    {
        std::syncbuf buffer(&destination);expect(buffer.sputn("abcd",4)==4&&buffer.pubsync()==0);
        expect(!buffer.emit()&&destination.received=="ab"&&destination.flushes==0);
        destination.room=8;expect(buffer.emit()&&destination.received=="abcd"&&destination.flushes==1);
        expect(buffer.emit()&&destination.received=="abcd"&&destination.flushes==1);
    }
    limited_buffer flush_failure;flush_failure.room=8;flush_failure.reject_sync=true;
    {
        std::syncbuf buffer(&flush_failure);buffer.sputn("value",5);buffer.pubsync();
        expect(!buffer.emit()&&flush_failure.received=="value"&&flush_failure.flushes==1);
        flush_failure.reject_sync=false;
        expect(buffer.emit()&&flush_failure.received=="value"&&flush_failure.flushes==2);
    }
    std::ostringstream first,second;
    {
        std::osyncstream a(first),b(second);a<<"a";b<<"b";a.swap(b);a<<'2';b<<'1';
    }
    expect(first.str()=="a1"&&second.str()=="b2");
    first.str(std::string());second.str(std::string());
    {
        std::osyncstream original(first);original<<"move";
        auto moved=std::move(original);expect(original.get_wrapped()==nullptr&&moved.get_wrapped()==first.rdbuf());
        moved<<'d';moved.emit();expect(first.str()=="moved");
    }
    first.str(std::string());second.str(std::string());
    {
        std::osyncstream old(first),incoming(second);old<<"old";incoming<<"new";
        old=std::move(incoming);expect(first.str()=="old"&&incoming.get_wrapped()==nullptr);old<<'!';
    }
    expect(first.str()=="old"&&second.str()=="new!");
    limited_buffer short_write;
    {
        std::osyncstream stream(&short_write);stream<<"four";stream.emit();expect(stream.bad()&&short_write.received=="fo");
        short_write.room=8;stream.clear();stream.emit();expect(stream.good()&&short_write.received=="four");
    }
    return runtime_unit::finish();
}
