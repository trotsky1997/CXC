// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <limits>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main(){
    static_assert(!std::is_copy_constructible_v<std::stringstream>);
    std::stringstream stream(std::string("abc"));
    expect(stream.tellg()==std::streampos(0)&&stream.tellp()==std::streampos(0));
    stream.put('X');stream.seekp(0,std::ios::end);stream.put('d');
    expect(stream.str()=="Xbcd");
    char text[5]{};stream.read(text,4);expect(stream.good()&&stream.gcount()==4&&text[3]=='d');
    stream.get();expect(stream.eof()&&stream.fail());
    stream.clear();stream.seekg(1);char character=0;stream.get(character);expect(character=='b');
    stream.unget();stream.get(character);expect(character=='b');
    stream.putback('B');stream.get(character);expect(character=='B'&&stream.str()=="XBcd");
    stream.seekg(-1,std::ios::beg);expect(stream.fail());
    stream.clear();stream.seekg(2);expect(stream.tellg()==std::streampos(2));
    stream.seekp(1);stream.write("yz",2);expect(stream.str()=="Xyzd"&&stream.peek()=='z');
    stream.setstate(std::ios::eofbit);stream.str(std::string("reset"));expect(stream.eof());
    stream.clear();expect(stream.get()=='r'&&stream.view()=="reset");
    std::stringbuf app(std::string("ab"),std::ios::out|std::ios::app);
    app.pubseekpos(0,std::ios::out);app.sputc('X');expect(app.str()=="abX");
    std::stringbuf ate(std::string("ab"),std::ios::out|std::ios::ate);
    expect(ate.pubseekoff(0,std::ios::cur,std::ios::out)==std::streampos(2));
    ate.pubseekpos(0,std::ios::out);ate.sputc('X');expect(ate.str()=="Xb");
    std::stringbuf readonly(std::string("ab"),std::ios::in);
    expect(readonly.sputc('x')==std::char_traits<char>::eof());
    std::stringbuf writeonly(std::ios::out);expect(writeonly.sgetc()==std::char_traits<char>::eof());
    std::stringbuf both(std::string("ab"));
    expect(both.pubseekoff(0,std::ios::cur)==std::streampos(-1));
    expect(both.pubseekoff(std::numeric_limits<std::streamoff>::min(),std::ios::beg)==std::streampos(-1));
    auto view=both.view();both.sputn(view.data(),2);expect(both.str()=="ab");
    both.pubseekpos(2,std::ios::out);view=both.view();both.sputn(view.data(),2);expect(both.str()=="abab");
    std::ostringstream original;original<<"ab";
    auto moved=std::move(original);moved<<'c';expect(moved.str()=="abc");
    original.str(std::string("x"));original.clear();original<<'y';expect(original.str()=="y"&&moved.str()=="abc");
    std::ostringstream other;other<<"12";moved.swap(other);moved<<3;other<<'d';
    expect(moved.str()=="123"&&other.str()=="abcd");
    std::istringstream input(std::string("abcd"));input.read(text,2);
    auto moved_input=std::move(input);expect(moved_input.gcount()==2&&moved_input.tellg()==std::streampos(2));
    moved_input.read(text,2);expect(text[0]=='c'&&text[1]=='d');
    auto owned=std::move(other).str();expect(owned=="abcd"&&other.view().empty());
    return runtime_unit::finish();
}
