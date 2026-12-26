using Bytes=unsigned char[4];
int main(){Bytes bytes{0,255,128,7}; bytes[0]=42; bytes[3]=bytes[0]; if(bytes[1]!=255)return 1;if(bytes[2]!=128)return 2;return bytes[3];}
