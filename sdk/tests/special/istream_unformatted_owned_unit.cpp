// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main(){
    std::istringstream stream(std::string("ab\ncd"));char text[8]{};
    stream.get(text,3);expect(std::string(text)=="ab"&&stream.gcount()==2&&stream.good());
    expect(stream.peek()=='\n'&&stream.gcount()==0);
    stream.ignore();expect(stream.gcount()==1);
    stream.getline(text,4);expect(std::string(text)=="cd"&&stream.gcount()==2&&stream.eof()&&!stream.fail());
    stream.get();expect(stream.fail());
    stream.clear();stream.seekg(0);stream.getline(text,3);
    expect(std::string(text)=="ab"&&stream.gcount()==3&&stream.good());
    expect(stream.readsome(text,2)==2&&text[0]=='c'&&text[1]=='d');
    expect(stream.peek()==std::char_traits<char>::eof()&&stream.eof()&&!stream.fail());
    stream.unget();expect(stream.good()&&stream.get()=='d');
    stream.putback('x');expect(stream.bad());
    stream.clear();stream.seekg(0);stream.read(text,8);
    expect(stream.gcount()==5&&stream.eof()&&stream.fail());
    std::istringstream lines(std::string("first\nsecond\n"));lines.get();std::string line;
    std::getline(lines,line);expect(line=="irst"&&lines.gcount()==1);
    std::getline(lines,line);expect(line=="second");
    std::getline(lines,line);expect(lines.fail()&&lines.eof());
    std::istringstream spaces(std::string(" \t\nword"));spaces>>std::ws;expect(spaces.peek()=='w');
    std::istringstream exact(std::string("ab\n"));char one[1]{};
    exact.getline(one,1);expect(exact.fail()&&one[0]=='\0');
    exact.clear();exact.ignore(2);exact.getline(one,1);expect(exact.good()&&exact.gcount()==1);
    return runtime_unit::finish();
}
