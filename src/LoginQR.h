// Local QR rendering. No code or authorization URL goes to an image service.
#ifndef YOUTUBE360_LOGINQR_H
#define YOUTUBE360_LOGINQR_H
#include <string>
#ifndef INT16_MAX
#define INT16_MAX 32767
#endif
#include "qrcodegen.c"
namespace YT360 {
inline void QRPut32(std::string& b,unsigned at,unsigned value){for(unsigned n=0;n<4;n++)b[at+n]=(char)(value>>(8*n));}
inline bool LoginQR(const std::string& url,std::string& bmp){
 bmp.clear();if(url.empty()||url.size()>1024)return false;
 uint8_t temp[qrcodegen_BUFFER_LEN_FOR_VERSION(20)],qr[qrcodegen_BUFFER_LEN_FOR_VERSION(20)];
 if(!qrcodegen_encodeText(url.c_str(),temp,qr,qrcodegen_Ecc_MEDIUM,1,20,qrcodegen_Mask_AUTO,true))return false;
 const int side=328,size=qrcodegen_getSize(qr),scale=side/(size+8),start=(side-size*scale)/2;
 if(scale<2)return false;
 const unsigned stride=(side*3+3)&~3u,bytes=54+stride*side;
 bmp.assign(bytes,'\0');bmp[0]='B';bmp[1]='M';QRPut32(bmp,2,bytes);QRPut32(bmp,10,54);QRPut32(bmp,14,40);QRPut32(bmp,18,side);QRPut32(bmp,22,side);bmp[26]=1;bmp[28]=24;QRPut32(bmp,34,stride*side);
 for(int y=0;y<side;y++)for(int x=0;x<side;x++){
  bool ink=x>=start&&y>=start&&x<start+size*scale&&y<start+size*scale&&qrcodegen_getModule(qr,(x-start)/scale,(y-start)/scale);
  unsigned at=54+(side-1-y)*stride+x*3;bmp[at]=bmp[at+1]=bmp[at+2]=ink?0:(char)255;
 }
 return true;
}
}
#endif
