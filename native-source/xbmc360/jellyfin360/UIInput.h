#pragma once
// Shared by the Xbox input path and the host regression probe. No platform types.
namespace JF360 {
inline unsigned int TintColor(unsigned int base,unsigned int tint) {
 unsigned int result=0;
 for(int shift=0;shift<32;shift+=8)result|=((((base>>shift)&255)*((tint>>shift)&255)/255)<<shift);
 return result;
}
class StickNavigation {
 int direction; unsigned int next;
public:
 StickNavigation():direction(0),next(0){}
 // Hysteresis: deliberate 43% push to enter; return inside 30% to re-arm.
 int Update(int x,int y,unsigned int now) {
  int ax=x<0?-x:x,ay=y<0?-y:y;
  if(ax<9830&&ay<9830){direction=0;return 0;}
  if(!direction){
   if(ax<14090&&ay<14090)return 0;
   direction=ax>ay?(x<0?3:4):(y<0?2:1);next=now+500;return direction;
  }
  // Keep the selected axis/direction until centered. Ignore diagonal chatter.
  if((direction==1&&y<9830)||(direction==2&&y>-9830)||(direction==3&&x>-9830)||(direction==4&&x<9830))return 0;
  if((int)(now-next)<0)return 0;
  next=now+180;return direction;
 }
};
}
