#ifndef YOUTUBE360_TVPLAYERLAYOUT_H
#define YOUTUBE360_TVPLAYERLAYOUT_H
namespace YT360 { namespace PlayerLayout {
static const int TimelineLeft=176;
static const int TimelineWidth=928;
static const int TimelineTop=570;
inline double Fraction(double at,double duration){double f=duration>0?at/duration:0;if(!(f>0))f=0;return f>1?1:f;}
inline float KnobX(double at,double duration,float diameter){return (float)(TimelineLeft+TimelineWidth*Fraction(at,duration)-diameter/2);}
inline float MarkerX(double at,double duration){return (float)(TimelineLeft+TimelineWidth*Fraction(at,duration)-1);}
} }
#endif
