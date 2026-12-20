struct S { S operator++(int)=default; }; S f(S& t){return t++;}
