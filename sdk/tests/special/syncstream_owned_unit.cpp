// SPDX-License-Identifier: Apache-2.0
#include <syncstream>
#include <sstream>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
struct observed_buffer:std::stringbuf{
    int flushes=0;
    explicit observed_buffer():std::stringbuf(std::ios::out){}
    int sync()override{++flushes;return 0;}
};
int main(){
    static_assert(!std::is_copy_constructible_v<std::syncbuf>);
    static_assert(!std::is_copy_constructible_v<std::osyncstream>);
    observed_buffer destination;
    {
        std::osyncstream stream(&destination);
        expect(stream.get_wrapped()==&destination&&stream.rdbuf()->get_wrapped()==&destination);
        stream<<"first"<<std::endl;
        expect(destination.str().empty()&&destination.flushes==0);
        stream.emit();expect(destination.str()=="first\n"&&destination.flushes==1);
        stream.emit();expect(destination.str()=="first\n"&&destination.flushes==1);
        stream<<std::emit_on_flush<<"second"<<std::flush;
        expect(destination.str()=="first\nsecond"&&destination.flushes==2);
        stream<<std::noemit_on_flush<<" third"<<std::flush;
        expect(destination.str()=="first\nsecond");
        stream<<std::flush_emit;
        expect(destination.str()=="first\nsecond third"&&destination.flushes==3);
        stream<<" end";
    }
    expect(destination.str()=="first\nsecond third end"&&destination.flushes==3);
    std::ostringstream plain;
    plain<<std::emit_on_flush<<"plain"<<std::flush_emit<<std::noemit_on_flush;
    expect(plain.str()=="plain");
    std::ostringstream formatting;formatting<<std::hex;
    {std::osyncstream separate(formatting);separate<<42;}
    expect(formatting.str()=="42");
    std::wostringstream wide;
    {std::wosyncstream stream(wide);stream<<L"wide "<<3;}
    expect(wide.str()==L"wide 3");
    std::syncbuf unattached;expect(unattached.get_wrapped()==nullptr&&!unattached.emit());
    std::osyncstream missing(nullptr);missing<<"pending";missing.emit();expect(missing.bad());
    return runtime_unit::finish();
}
