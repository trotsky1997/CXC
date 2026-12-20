#define CX 1
#if 0
#error forbidden
#elifndef CX
#error also_forbidden
#elifdef CX
#define GOOD true
#else
#error unreachable
#endif
static_assert(GOOD);
static_assert(sizeof(10uz)==sizeof(sizeof(1)));
static_assert(decltype(1Z)(-1)<0);
static_assert(decltype(1uZ)(-1)>0);
static_assert(0o7'65u == 501u);
static_assert(0O000 == 0);
static_assert(0o21uz == 17);
#if 0o10!=8 || 010!=8 || 0b1000!=8
#error wrong
#endif
#if __has_embed("blob.bin" offset(1) limit(2))!=__STDC_EMBED_FOUND__
#error embed
#endif
#if __has_embed("blob.bin" offset(4))!=__STDC_EMBED_EMPTY__
#error empty
#endif
constexpr unsigned char blob[]={
#embed "blob.bin" offset(1) limit(2) prefix(4,) suffix(,5)
};
constexpr unsigned char empty[]={
#embed "blob.bin" offset(9) if_empty(12)
};
static_assert(sizeof(blob)==4 && blob[0]==4 && blob[1]==1 && blob[2]==2 && blob[3]==5);
static_assert(sizeof(empty)==1 && empty[0]==12);
int main(){return blob[1]+blob[2]-3;}
