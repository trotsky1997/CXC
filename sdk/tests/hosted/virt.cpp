struct Base { virtual int f(int n) pre(n>0) post(r: r>0) {return n;} }; struct D: Base { int f(int n) override {return n+1;} };
