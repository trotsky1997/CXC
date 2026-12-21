// P2953R5
struct Item { int id; Item& operator=(const Item&) && = default; };
