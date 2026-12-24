// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <locale>
#include "runtime_ieee_test.hpp"

namespace {
struct event_record {std::ios_base::event event;int index;std::ios_base* stream;long value;};
event_record events[128]{};unsigned event_count=0;
int value_slot=std::ios_base::xalloc();
int pointer_slot=std::ios_base::xalloc();
int registration_slot=std::ios_base::xalloc();
void record(std::ios_base::event event,std::ios_base& stream,int index){
    if(event_count<128)events[event_count++]={event,index,&stream,stream.iword(value_slot)};
}
void register_during_dispatch(std::ios_base::event event,std::ios_base& stream,int index){
    record(event,stream,index);
    if(event==std::ios_base::imbue_event&&!stream.iword(registration_slot)){
        stream.iword(registration_slot)=1;
        stream.register_callback(record,200);
    }
}
struct payload {
    static inline int alive=0;
    int value;
    explicit payload(int input):value(input){++alive;}
    payload(const payload& other):value(other.value){++alive;}
    ~payload(){--alive;}
};
void own_payload(std::ios_base::event event,std::ios_base& stream,int index){
    auto*& pointer=stream.pword(index);
    if(event==std::ios_base::erase_event){delete static_cast<payload*>(pointer);pointer=nullptr;}
    else if(event==std::ios_base::copyfmt_event&&pointer)pointer=new payload(*static_cast<payload*>(pointer));
}
void attach_payload(std::ios_base& stream,int value){
    stream.pword(pointer_slot)=new payload(value);
    stream.register_callback(own_payload,pointer_slot);
}
}

int main(){
    {
        const int first=std::ios_base::xalloc(),second=std::ios_base::xalloc();
        runtime_unit::expect(first>=0&&second>first);
        std::ostringstream stream;int object=3;
        runtime_unit::expect(stream.iword(first)==0&&stream.pword(first)==nullptr);
        stream.iword(first)=42;stream.pword(first)=&object;
        stream.iword(second+32)=91;
        runtime_unit::expect(stream.iword(first)==42&&stream.pword(first)==&object);
        runtime_unit::expect(stream.iword(second+31)==0&&stream.pword(second+32)==nullptr);
    }
    event_count=0;
    {
        std::ostringstream source;source.iword(value_slot)=41;
        source.register_callback(record,11);source.register_callback(record,22);
        source.imbue(std::locale::classic());
        runtime_unit::expect(event_count==2&&events[0].index==22&&events[1].index==11);
        runtime_unit::expect(events[0].event==std::ios_base::imbue_event);
        std::ostringstream destination;destination.iword(value_slot)=7;destination.register_callback(record,33);
        auto* buffer=destination.rdbuf();destination.setstate(std::ios::eofbit);
        source.width(9);source.precision(4);source.fill('_');source.setf(std::ios::hex,std::ios::basefield);
        destination.copyfmt(source);
        runtime_unit::expect(event_count==5);
        runtime_unit::expect(events[2].event==std::ios_base::erase_event&&events[2].index==33&&events[2].value==7);
        runtime_unit::expect(events[3].event==std::ios_base::copyfmt_event&&events[3].index==22&&events[3].value==41);
        runtime_unit::expect(events[4].event==std::ios_base::copyfmt_event&&events[4].index==11);
        runtime_unit::expect(destination.eof()&&destination.rdbuf()==buffer&&destination.width()==9&&destination.precision()==4&&destination.fill()=='_');
        source.iword(value_slot)=99;runtime_unit::expect(destination.iword(value_slot)==41);
        destination.copyfmt(destination);runtime_unit::expect(event_count==5);
    }
    runtime_unit::expect(event_count==9&&events[5].event==std::ios_base::erase_event&&events[5].index==22&&events[5].value==41);
    runtime_unit::expect(events[7].event==std::ios_base::erase_event&&events[7].index==22&&events[7].value==99);
    event_count=0;
    {
        std::ostringstream stream;stream.register_callback(register_during_dispatch,100);
        stream.imbue(std::locale::classic());
        runtime_unit::expect(event_count==1&&events[0].index==100);
        stream.imbue(std::locale::classic());
        runtime_unit::expect(event_count==3&&events[1].index==200&&events[2].index==100);
    }
    {
        std::ostringstream source,destination;attach_payload(source,12);attach_payload(destination,34);
        runtime_unit::expect(payload::alive==2);
        auto* original=static_cast<payload*>(source.pword(pointer_slot));
        destination.copyfmt(source);
        auto* copied=static_cast<payload*>(destination.pword(pointer_slot));
        runtime_unit::expect(payload::alive==2&&copied!=original&&copied->value==12);
        original->value=56;runtime_unit::expect(copied->value==12);
    }
    runtime_unit::expect(payload::alive==0);
    {
        std::ostringstream source;attach_payload(source,17);
        auto* original=source.pword(pointer_slot);
        std::ostringstream moved(std::move(source));
        runtime_unit::expect(moved.pword(pointer_slot)==original&&source.pword(pointer_slot)==nullptr&&payload::alive==1);
        std::ostringstream destination;attach_payload(destination,24);
        destination=std::move(moved);
        runtime_unit::expect(payload::alive==1&&destination.pword(pointer_slot)==original&&moved.pword(pointer_slot)==nullptr);
        std::ostringstream other;destination.swap(other);
        runtime_unit::expect(other.pword(pointer_slot)==original&&destination.pword(pointer_slot)==nullptr);
    }
    runtime_unit::expect(payload::alive==0);
    {
        std::ostringstream stream;
        auto& fallback=stream.iword(-1);runtime_unit::expect(stream.bad()&&fallback==0);fallback=99;
        stream.clear();runtime_unit::expect(stream.iword(-1)==0&&stream.bad());
    }
#if defined(__cpp_exceptions)
    {
        event_count=0;
        std::ostringstream source,destination;
        source.exceptions(std::ios::failbit);source.register_callback(record,71);
        destination.setstate(std::ios::failbit);bool threw=false;
        try{destination.copyfmt(source);}catch(const std::ios_base::failure&){threw=true;}
        runtime_unit::expect(threw&&event_count==1&&events[0].event==std::ios_base::copyfmt_event);
        destination.exceptions(std::ios::goodbit);
    }
#endif
    return runtime_unit::finish();
}
