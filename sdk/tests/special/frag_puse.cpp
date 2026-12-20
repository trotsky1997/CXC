import cx.secret;
template<class T> concept Complete = requires { sizeof(T); };
static_assert(!Complete<Hidden>);
static_assert(twice(base) == 24);
int main() {
    auto h=make_hidden(17);
    int v=read_hidden(h);
    release(h);
    return v!=18 || after_init()!=41 || inc(1)!=2;
}
