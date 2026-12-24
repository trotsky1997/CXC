// SPDX-License-Identifier: Apache-2.0
#include <sstream>
#include <iomanip>
#include <limits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main(){
    std::istringstream numbers(std::string("0x2a 077 42 -1"));
    int hex=0,oct=0,decimal=0;unsigned negative=0;
    numbers>>std::setbase(0)>>hex>>oct>>decimal>>negative;
    expect(hex==42&&oct==63&&decimal==42&&negative==std::numeric_limits<unsigned>::max());
    expect(numbers.eof()&&!numbers.fail()&&bool(numbers));
    std::istringstream punctuation(std::string("123,4"));int first=0,last=0;
    punctuation>>first;expect(first==123&&punctuation.peek()==',');punctuation.get();punctuation>>last;expect(last==4);
    std::istringstream overflow(std::string("999999999999999999999999999999"));int large=0;
    overflow>>large;expect(large==std::numeric_limits<int>::max()&&overflow.fail()&&overflow.eof());
    std::istringstream minimum(std::string("-9223372036854775808"));long long lowest=0;minimum>>lowest;
    expect(lowest==std::numeric_limits<long long>::min()&&!minimum.fail());
    std::istringstream malformed(std::string("--1"));int invalid=7;malformed>>invalid;
    expect(invalid==0&&malformed.fail());malformed.clear();expect(malformed.peek()=='-');
    std::istringstream boolean(std::string("true false 2"));bool a=false,b=true,c=false;
    boolean>>std::boolalpha>>a>>b>>std::noboolalpha>>c;expect(a&&!b&&c&&boolean.fail());
    std::istringstream empty(std::string(" "));bool unchanged=true;empty>>unchanged;expect(unchanged&&empty.fail());
    std::istringstream raw(std::string(" x"));char character=0;raw>>std::noskipws>>character;expect(character==' ');
    raw>>std::skipws>>character;expect(character=='x');
    std::istringstream bounded(std::string("abcdef rest"));char word[4]{};bounded>>word;
    expect(std::string(word)=="abc"&&bounded.peek()=='d');std::string tail;bounded>>std::setw(2)>>tail;
    expect(tail=="de"&&bounded.peek()=='f');
    std::istringstream floating(std::string("1.25 -2e2 3tail"));double x=0,y=0;float z=0;
    floating>>x>>y>>z;expect(x==1.25&&y==-200.0&&z==3.0f&&floating.peek()=='t');
    std::istringstream bad_exponent(std::string("1e+"));double bad=9;bad_exponent>>bad;expect(bad==0&&bad_exponent.fail());
    std::istringstream too_big(std::string("1e9999"));too_big>>bad;expect(bad==std::numeric_limits<double>::max()&&too_big.fail());
    std::wistringstream wide(std::wstring(L" 42 word"));int value=0;std::wstring wide_word;wide>>value>>wide_word;
    expect(value==42&&wide_word==L"word");
    return runtime_unit::finish();
}
