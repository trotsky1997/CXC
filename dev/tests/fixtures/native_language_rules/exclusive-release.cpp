int main() {
    int value=1;
    {
        int& loan=value;
        loan=42;
        int observed=loan;
        if(observed!=42)return 2;
    }
    return value;
}
