// SPDX-License-Identifier: Apache-2.0
#include <streambuf>
#include <istream>
#include <ostream>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
struct area_buffer : std::streambuf {
    char input[3]{'a','b','c'},output[4]{};
    int syncs=0;
    area_buffer(){setg(input,input,input+3);setp(output,output+4);}
    void rewind(){setg(input,input,input+3);}
    int sync()override{++syncs;return 0;}
};
int main(){
    area_buffer buffer;
    expect(buffer.in_avail()==3&&buffer.sgetc()=='a'&&buffer.sbumpc()=='a');
    expect(buffer.snextc()=='c'&&buffer.sungetc()=='b'&&buffer.sputbackc('a')=='a');
    char input[5]{};expect(buffer.sgetn(input,5)==3&&input[0]=='a'&&input[2]=='c');
    expect(buffer.sgetc()==std::char_traits<char>::eof());
    expect(buffer.sputc('x')=='x'&&buffer.sputn("yz12",4)==3);
    expect(buffer.output[0]=='x'&&buffer.output[3]=='1'&&buffer.sputc('!')==std::char_traits<char>::eof());
    std::ostream output(&buffer);
    output.put('!');expect(output.bad()&&output.fail());
    buffer.rewind();std::istream stream(&buffer);
    stream.read(input,5);expect(stream.gcount()==3&&stream.eof()&&stream.fail());
    stream.clear();stream.seekg(0);expect(stream.fail());
    area_buffer tied_buffer;std::ostream tied(&tied_buffer);
    buffer.rewind();stream.clear();stream.tie(&tied);
    char character=0;stream.get(character);expect(character=='a'&&tied_buffer.syncs==1);
    tied<<std::unitbuf;tied.put('q');expect(tied_buffer.syncs==2);
    return runtime_unit::finish();
}
