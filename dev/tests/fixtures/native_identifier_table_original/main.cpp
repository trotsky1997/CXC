// Actual IdentifierTable/Arena/TokenKind product owners, no synthetic lookup.
#include "lex/identifier_table.h"
#include <cstring>
static Identifier* intern(IdentifierTable& t,const char* s) {
    return t.intern(s,static_cast<uint32_t>(std::strlen(s)));
}
static bool keyword(IdentifierTable& t,const char* s,TokenKind k) {
    TokenKind actual=TokenKind::KW_AUTO;
    return intern(t,s)->simple_token(actual) && actual==k;
}
static bool ordinary(IdentifierTable& t,const char* s) {
    TokenKind actual=TokenKind::KW_AUTO;
    return !intern(t,s)->simple_token(actual);
}
static void spelling(char (&s)[7],unsigned value) {
    s[0]='_';s[1]='n';s[6]=0;
    for (unsigned i=6;i>2;--i) { s[i-1]=static_cast<char>('0'+value%10);value/=10; }
}
int main() {
    Arena arena;
    IdentifierTable table(arena,SourceLanguage::Cxx,false);
    if (table.size()!=0||table.language()!=SourceLanguage::Cxx) return 1;
    char source[]="_tag";
    auto* a=table.intern(source,4);
    source[1]='X';
    if (a->id!=0||a->length!=4||a->spelling==source||std::memcmp(a->spelling,"_tag",5)!=0||
        a->macro!=nullptr||a->macro_open_serial!=0||a->parameter_slot!=0||a->role!=0) return 2;
    if (intern(table,"_tag")!=a||table.size()!=1||!ordinary(table,"_tag")) return 3;
    auto* longer=intern(table,"_tagged");
    if (longer==a||longer->id!=1||table.size()!=2||intern(table,"_tagged")!=longer) return 4;
    char counted[4]={'a',0,static_cast<char>(0xff),'z'};
    auto* binary=table.intern(counted,4);auto* prefix=table.intern(counted,1);
    if (binary==prefix||binary->id!=2||prefix->id!=3||binary->length!=4||
        std::memcmp(binary->spelling,counted,4)!=0||binary->spelling[4]!=0) return 5;
    counted[2]=0;
    if (static_cast<unsigned char>(binary->spelling[2])!=255||
        table.intern(counted,4)==binary||table.size()!=5) return 6;
    char empty[1]={0};
    auto* e=table.intern(empty,0);
    if(e->length!=0||e->spelling[0]!=0||table.intern(empty,0)!=e||e->id!=5) return 7;
    const char* longname="long_identifier_spelling_0123456789";
    auto* l=intern(table,longname);
    if (l->id!=6||l->length!=std::strlen(longname)||intern(table,longname)!=l||
        std::memcmp(l->spelling,longname,l->length+1)!=0) return 8;
    if (!keyword(table,"if",TokenKind::KW_IF)||!keyword(table,"and",TokenKind::OP_LAND)||
        !ordinary(table,"concept")||!ordinary(table,"requires")||!ordinary(table,"char8_t")) return 9;
    IdentifierTable cpp20(arena,SourceLanguage::Cxx,true);
    if (!keyword(cpp20,"concept",TokenKind::KW_CONCEPT)||!keyword(cpp20,"requires",TokenKind::KW_REQUIRES)||
        !keyword(cpp20,"char8_t",TokenKind::KW_CHAR8_T)||intern(cpp20,"_tag")==a) return 10;
    IdentifierTable c17(arena,SourceLanguage::C,false,CEdition::C17,false);
    if (c17.language()!=SourceLanguage::C||!keyword(c17,"if",TokenKind::KW_IF)||
        !keyword(c17,"_Bool",TokenKind::KW_BOOL)||!keyword(c17,"auto",TokenKind::KW_REGISTER)||
        !keyword(c17,"restrict",TokenKind::KW_RESTRICT)||!ordinary(c17,"bool")||
        !ordinary(c17,"nullptr")||!ordinary(c17,"typeof")||!ordinary(c17,"and")) return 11;
    IdentifierTable c23(arena,SourceLanguage::C,false,CEdition::C23,false);
    if (!keyword(c23,"auto",TokenKind::KW_AUTO)||!keyword(c23,"bool",TokenKind::KW_BOOL)||
        !keyword(c23,"nullptr",TokenKind::KW_NULLPTR)||!keyword(c23,"typeof",TokenKind::KW_TYPEOF)||
        !keyword(c23,"typeof_unqual",TokenKind::KW_TYPEOF_UNQUAL)||!ordinary(c23,"concept")) return 12;
    IdentifierTable gnu(arena,SourceLanguage::C,false,CEdition::C17,true);
    if (!keyword(gnu,"typeof",TokenKind::KW_TYPEOF)||!keyword(gnu,"asm",TokenKind::KW_ASM)||
        !ordinary(c17,"asm")) return 13;
    std::vector<const MacroDefinition*> macros;
    table.current_macros(macros);cpp20.current_macros(macros);c23.current_macros(macros);
    if (!macros.empty()) return 14;
    Arena growth_arena;
    IdentifierTable growth(growth_arena);
    auto* first=intern(growth,"first");
    const auto initial_reserve=growth_arena.bytes_reserved();
    Identifier* entries[1100]={};
    for (unsigned i=0;i<1100;++i) {
        char key[7];spelling(key,i);
        auto* p=growth.intern(key,6);entries[i]=p;
        if (p->id!=i+1||p->length!=6||p->spelling==key||std::memcmp(p->spelling,key,7)!=0||
            p->keyword!=0||p->macro!=nullptr||growth.size()!=i+2) return 15;
        key[2]='X';
        if (p->spelling[2]=='X') return 16;
    }
    if (growth_arena.bytes_reserved()<=initial_reserve||first->id!=0||
        intern(growth,"first")!=first||growth.size()!=1101) return 17;
    for (unsigned i=0;i<1100;++i) {
        char key[7];spelling(key,i);
        auto* p=growth.intern(key,6);
        if(p!=entries[i]||p->id!=i+1||std::memcmp(p->spelling,key,7)!=0||
           p->spelling[6]!=0||growth.size()!=1101) return 18;
    }
    growth.current_macros(macros);
    if (!macros.empty()||intern(growth,"first")!=first||growth.size()!=1101) return 19;
    return 42;
}
