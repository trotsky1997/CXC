export module cx.bad_late;
export int transform(int);
module :private;
int transform(int n){ return private_unknown(n); }
