// P2953R5
struct Item { int id; Item& operator=(const Item&) & = default; };
int main(){Item a{0};a=Item{42};return a.id!=42;}
