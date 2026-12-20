export module cx.bad_inline;
export inline int foo();
inline int bar();
export struct A { inline int get(); };
module :private;
int foo(){return 0;}
int bar(){return 1;}
int A::get(){return 4;}
