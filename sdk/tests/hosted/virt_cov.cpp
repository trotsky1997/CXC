int hits;bool check(){++hits;return true;}
struct X{virtual X* clone() pre(check()) post(r:r!=nullptr&&check())=0;};struct Y{virtual int g(){return 3;}};
struct D:Y,X{D* clone()override pre(check())post(r:r!=nullptr&&check()){return this;}};
X* by(X&b){return b.clone();}int main(){D d;return by(d)!=static_cast<X*>(&d)||hits!=4;}
