using Bytes=unsigned char[4];
int write(int n){Bytes bytes{0,255,128,7};bytes[0]=n;return bytes[0];}
