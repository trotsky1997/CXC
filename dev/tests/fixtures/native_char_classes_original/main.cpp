// Direct actual original character-class range boundary API.
#include "preprocess/lexer/char_classes.h"
int main() {
    if (IsAnnexE1Allowed(0xa7)||!IsAnnexE1Allowed(0xa8)||IsAnnexE1Allowed(0xa9)) return 1;
    if (!IsAnnexE1Allowed(0x10000)||!IsAnnexE1Allowed(0x1fffd)||IsAnnexE1Allowed(0x1fffe)) return 2;
    if (!IsAnnexE1Allowed(0xefffd)||IsAnnexE1Allowed(0xefffe)||IsAnnexE1Allowed(-1)) return 3;
    if (IsAnnexE2DisallowedInitially(0x2ff)||!IsAnnexE2DisallowedInitially(0x300)||
        !IsAnnexE2DisallowedInitially(0x36f)||IsAnnexE2DisallowedInitially(0x370)) return 4;
    if (!IsAnnexE2DisallowedInitially(0xfe20)||!IsAnnexE2DisallowedInitially(0xfe2f)||
        IsAnnexE2DisallowedInitially(0xfe30)) return 5;
    if (!IsC99IdentifierCharacter(0x660,false)||IsC99IdentifierCharacter(0x660,true)||
        !IsC99IdentifierCharacter(0x669,false)||IsC99IdentifierCharacter(0x669,true)) return 6;
    if (!IsC99IdentifierCharacter(0xaa,true)||IsC99IdentifierCharacter(0xab,true)||
        !IsC99IdentifierCharacter(0xac00,true)||!IsC99IdentifierCharacter(0xd7a3,true)) return 7;
    if (IsC99IdentifierCharacter(0xd7a4,true)||IsC99IdentifierCharacter(0x10000,false)||
        IsC99IdentifierCharacter(-1,false)) return 8;
    if (!IsBasicSourceCharacter(' ')||!IsBasicSourceCharacter('\n')||!IsBasicSourceCharacter('~')||
        IsBasicSourceCharacter('$')||IsBasicSourceCharacter('@')||IsBasicSourceCharacter(0x60)||
        IsBasicSourceCharacter(-1)||IsBasicSourceCharacter(0x7f)) return 9;
    return 42;
}
