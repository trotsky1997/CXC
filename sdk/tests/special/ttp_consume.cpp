import cxc.ttp;
template<class T> concept greater=sizeof(T)>1;
template<class T> inline constexpr auto v=sizeof(T);
int main(){ using s=traits<greater,v>;return s::query<char>()!=0 || s::query<int>()!=sizeof(int) || inc<greater>(3)!=4; }
