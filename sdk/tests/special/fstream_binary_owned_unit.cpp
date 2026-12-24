// SPDX-License-Identifier: Apache-2.0
#include <fstream>
#include <limits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main(){
    const char payload[]{0,'\n','\r',char(255),'A'};
    {
        std::ofstream output("cx-fstream-binary-owned.tmp",std::ios::binary|std::ios::trunc);
        expect(output.is_open()&&output.good());
        output.write(payload,5);output.flush();expect(output.good()&&output.tellp()==std::streampos(5));
        output.close();expect(!output.is_open()&&!output.fail());
    }
    std::ifstream input(std::string("cx-fstream-binary-owned.tmp"),std::ios::binary);
    char received[8]{};input.read(received,5);
    expect(input.gcount()==5&&input.good());
    for(int i=0;i<5;++i)expect(received[i]==payload[i]);
    input.read(received,1);expect(input.gcount()==0&&input.eof()&&input.fail());
    input.clear();input.seekg(2);expect(input.get()==13);
    input.unget();expect(input.get()==13&&input.peek()==255);
    expect(input.tellg()==std::streampos(3));
    expect(input.rdbuf()->pubsync()==0&&input.get()==255);
    input.close();expect(!input.is_open());
    {
        std::fstream update("cx-fstream-binary-owned.tmp",std::ios::in|std::ios::out|std::ios::binary);
        expect(update.peek()==0&&update.tellg()==std::streampos(0));
        update.put('Z');expect(update.good()&&update.tellp()==std::streampos(1));
        update.seekg(0);expect(update.get()=='Z');
        update.seekp(0,std::ios::end);update.put('Q');update.seekg(0);
        update.read(received,6);
        expect(update.gcount()==6&&received[0]=='Z'&&received[4]=='A'&&received[5]=='Q');
    }
    std::filebuf position;
    expect(position.open("cx-fstream-position-owned.tmp",std::ios::out|std::ios::binary)!=nullptr);
    const std::streamoff distant=(std::streamoff(1)<<32)+7;
    expect(position.pubseekoff(distant,std::ios::beg,std::ios::out)==std::streampos(distant));
    expect(position.pubseekoff(0,std::ios::cur,std::ios::out)==std::streampos(distant));
    // Positioning alone creates no multi-gigabyte file contents.
    expect(position.pubseekpos(0,std::ios::out)==std::streampos(0));
    expect(position.close()!=nullptr);
    return runtime_unit::finish();
}
