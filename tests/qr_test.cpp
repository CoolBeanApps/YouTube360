#include <fstream>
#include <cstdio>
#include "LoginQR.h"
int main(int argc,char** argv){
 if(argc!=2)return 1;
 std::string bmp;
 if(YT360::LoginQR("",bmp)||YT360::LoginQR(std::string(1025,'x'),bmp))return 2;
 const char* urls[]={"https://www.google.com/device","https://accounts.google.com/o/oauth2/device/usercode?user_code=ABCD-EFGH&test=local-qr-decoding"};
 for(int n=0;n<2;n++){
  if(!YT360::LoginQR(urls[n],bmp)||bmp.size()!=322806||bmp.substr(0,2)!="BM")return 3;
  char filename[1024];std::sprintf(filename,"%s/login-qr-%d.bmp",argv[1],n);std::ofstream out(filename,std::ios::binary);out.write(bmp.data(),bmp.size());if(!out.good())return 4;
 }
 std::puts("Local QR generation and input bounds passed; decode the two generated BMP files independently.");return 0;
}
