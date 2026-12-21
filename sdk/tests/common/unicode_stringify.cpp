#define SPELL(a) #a
constexpr int \u{3b1} = 40;
constexpr int \N{GREEK SMALL LETTER BETA}=2;
int main(){
    const char* a=SPELL(\u{3B1});
    const char* b=SPELL(\N{GREEK SMALL LET\
TER BETA});
    return α+β!=42 || (unsigned char)a[0]!=0xce || (unsigned char)a[1]!=0xb1 || a[2]!=0
        || (unsigned char)b[0]!=0xce || (unsigned char)b[1]!=0xb2 || b[2]!=0;
}
