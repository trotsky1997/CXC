int main() {
    int owner=41;
    {
        const int& first=owner;
        const int& second=owner;
        if(first!=second || owner!=41)return 1;
    }
    owner=42;
    return owner;
}
