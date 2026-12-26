using Bytes=unsigned char[4];
const unsigned char& leak(){Bytes bytes{0,255,128,7};return bytes[1];}
