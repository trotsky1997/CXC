// SPDX-License-Identifier: Apache-2.0
import std;
int main() {
    std::mbstate_t state{};char16_t value=0;
    if(std::mbrtoc16(&value,"A",1,&state)!=1||value!=u'A')return 1;
    auto* file=std::tmpfile();if(!file)return 2;
    if(std::fwide(file,1)<=0||std::fputwc(L'A',file)!=L'A')return 3;
    std::fpos_t position{};if(std::fgetpos(file,&position)||position.offset!=1)return 4;
    if(std::fclose(file))return 5;
    int quotient=0;if(std::remquo(7.0,2.0,&quotient)!=-1.0)return 6;
    std::error_code ec;auto capacity=std::filesystem::space(".",ec);
    if(ec||capacity.capacity==std::uintmax_t(-1))return 7;
    std::full_extent_t extent=std::full_extent;(void)extent;
    return 0;
}
