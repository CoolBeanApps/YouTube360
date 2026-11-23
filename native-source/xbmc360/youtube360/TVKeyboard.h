#ifndef YOUTUBE360_TV_KEYBOARD_H
#define YOUTUBE360_TV_KEYBOARD_H
namespace YT360 {
namespace Keyboard {
enum { First=1600,Count=36,Rows=4,Space=1640,Delete=1641,Submit=1642,Results=1510 };
enum Direction { Left,Right,Up,Down };
inline int Length(int row){const int lengths[]={10,9,7,10};return row>=0&&row<Rows?lengths[row]:0;}
inline int Start(int row){const int starts[]={0,10,19,26};return row>=0&&row<Rows?First+starts[row]:First;}
inline char Key(int id){const char* keys="qwertyuiopasdfghjklzxcvbnm1234567890";return id>=First&&id<First+Count?keys[id-First]:0;}
inline int Row(int id){for(int row=Rows-1;row>=0;row--)if(id>=Start(row)&&id<Start(row)+Length(row))return row;return -1;}
inline int Move(int id,Direction direction,bool results){
 if(Key(id)){
  int row=Row(id),col=id-Start(row);
  if(direction==Left)return col?id-1:102;
  if(direction==Right)return col+1<Length(row)?id+1:results?Results:id;
  int next=row+(direction==Up?-1:1);if(next<0)return id;if(next>=Rows)return Submit;
  int centered=2*col+10-Length(row),target=(centered-(10-Length(next))+1)/2;
  if(target<0)target=0;if(target>=Length(next))target=Length(next)-1;return Start(next)+target;
 }
 if(id==Submit){if(direction==Left)return 102;if(direction==Right)return results?Results:Submit;return direction==Up?Start(Rows-1)+Length(Rows-1)/2:Submit;}
 return id;
}
}
}
#endif
