using Bytes=unsigned char[4];
int main(){Bytes bytes{0,255,128,7};bytes[0]=256;return bytes[0];}
