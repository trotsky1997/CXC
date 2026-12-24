#include <cwchar>
int main() {
    wchar_t text[]=L" a  b";
    wchar_t* state=nullptr;
    wchar_t* a=std::wcstok(text,L" ",&state);
    wchar_t* b=std::wcstok(nullptr,L" ",&state);
    if(!a || !b || a[0]!=L'a' || a[1] || b[0]!=L'b' || b[1])return 1;
    if(std::wcstok(nullptr,L" ",&state)!=nullptr)return 2;
    wchar_t whole[]=L"x:y";
    wchar_t* other=nullptr;
    return std::wcstok(whole,L"",&other)==whole && std::wcstok(nullptr,L"",&other)==nullptr ? 42:3;
}
